#include "game/io/CRemoteMemory.h"

#include <string.h>
#include <wchar.h>

#include "game/core/CFiber.h"
#include "game/core/Memory.h"
#include "game/input/Pad.h"
#include "game/io/SaveData.h"
#include "game/script/CPpuEnv.h"
#include "game/text/Message.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiPersonalData.h"
#include "revolution/os.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSCrc.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSMessage.h"
#include "revolution/os/OSThread.h"
#include "revolution/os/OSTime.h"
#include "revolution/wpad.h"

#define CHANNEL_COUNT 4
#define BLOCK_COUNT 2
#define TOY_COUNT 12
#define NO_BLOCK 3
#define STACK_SIZE 0x8000
#define RETRY_COUNT 3
#define RETRY_TIME OSMillisecondsToTicks(1000)
#define MAGIC 'WPSJ'

namespace {

// The controller has two of them. A write changes the older one, so the other is still good if it fails.
struct Block {
    u32 magic;
    u16 version;
    u8 format;
    u8 generation; // 0 or 1. Different in the two blocks when the first is the newer one.
    SavedToy toys[TOY_COUNT];
    u32 checksum; // Of everything before it

    bool IsValid() const {
        if (magic != MAGIC) {
            return false;
        }
        return OSCalcCRC32(reinterpret_cast<const u8*>(this), offsetof(Block, checksum)) == checksum;
    }
} __attribute__((aligned(32)));

// What the thread does. The high half of a message. The low half is the channel.
enum Command {
    COMMAND_CONNECTION,
    COMMAND_FINISH_READING,
    COMMAND_READ_BACK,
    COMMAND_FINISH_WRITING,
    COMMAND_READ_AGAIN,
    COMMAND_WRITE_AGAIN,
    COMMAND_READ_BACK_AGAIN,
    COMMAND_STOP,
};

CRemoteMemory* spMemories[CHANNEL_COUNT];
Block sBuffers[CHANNEL_COUNT][BLOCK_COUNT]; // Of the transfers
Block sBlocks[CHANNEL_COUNT][BLOCK_COUNT];  // The last good data
long sResults[CHANNEL_COUNT];
long sConnectionResults[CHANNEL_COUNT];
CPiiBox sEmptyBox(CPiiBox::TYPE_REMOTE, 0);
OSThread sThread;
OSMessageQueue sQueue;
OSMessage sMessages[16];
OSAlarm sAlarms[CHANNEL_COUNT + 1];
u8* spStack;
bool sIsReady;

inline OSMessage MakeMessage(int command, int channel) {
    return reinterpret_cast<OSMessage>(command << 16 | channel);
}

void OnAlarm(OSAlarm* alarm, OSContext* context);
void OnConnection(s32 channel, s32 result);
void OnRead(s32 channel, s32 result);
void OnWrite(s32 channel, s32 result);
void OnReadBack(s32 channel, s32 result);

inline void SendLater(OSAlarm* alarm, OSMessage message, OSTime time) {
    OSCancelAlarm(alarm);
    OSSetAlarmUserData(alarm, message);
    OSSetAlarm(alarm, time, OnAlarm);
}

inline u32 FindNewestBlock(const Block* blocks) {
    const Block* second = &blocks[1];
    if (blocks->generation != second->generation) {
        if (blocks->IsValid()) {
            return 0;
        }
        if (second->IsValid()) {
            return 1;
        }
    } else {
        if (second->IsValid()) {
            return 1;
        }
        if (blocks->IsValid()) {
            return 0;
        }
    }
    return NO_BLOCK;
}

} // namespace

inline CRemoteMemory::Flags operator|(CRemoteMemory::Flags a, CRemoteMemory::Flags b) {
    return static_cast<CRemoteMemory::Flags>(static_cast<u32>(a) | static_cast<u32>(b));
}

inline void CRemoteMemory::SetState(Flags state) {
    if ((flags_ & FLAGS_STATE) == state) {
        flags_ &= ~FLAG_BUSY;
    } else {
        flags_ &= ~(FLAGS_STATE | FLAG_BUSY | FLAG_WRITTEN | FLAG_BOX_READY);
        flags_ |= FLAG_ABORTED | state;
    }
}

inline void CRemoteMemory::ReadAgainLater() {
    BOOL enabled = OSDisableInterrupts();
    if (HasConnectionChanged()) {
        flags_ = (flags_ | FLAG_READ_AGAIN) & ~FLAG_CONNECTION_CHANGED;
    }
    OSRestoreInterrupts(enabled);
}

inline void CRemoteMemory::WriteBlock(int channel) {
    CRemoteMemory* memory = spMemories[channel];
    switch (WPADWriteGameData(channel, reinterpret_cast<u8*>(sBuffers[channel]) + memory->transferOffset_,
                              memory->transferSize_, memory->blockOffset_ + memory->transferOffset_, OnWrite)) {
    case WPAD_ERR_NONE:
    case WPAD_ERR_BUSY:
        break;
    case WPAD_ERR_NO_CONTROLLER:
    default:
        memory->Fail(FLAG_NO_CONTROLLER);
        break;
    }
}

inline void CRemoteMemory::ReadBack(int channel) {
    CRemoteMemory* memory = spMemories[channel];
    switch (WPADReadGameData(channel, reinterpret_cast<u8*>(&sBuffers[channel][1]) + memory->transferOffset_,
                             memory->transferSize_, memory->blockOffset_ + memory->transferOffset_, OnReadBack)) {
    case WPAD_ERR_NONE:
    case WPAD_ERR_BUSY:
        break;
    case WPAD_ERR_INVALID:
    case WPAD_ERR_NOPERM:
    case WPAD_ERR_BROKEN:
    default:
        memory->Fail(FLAG_FATAL_ERROR);
        break;
    case WPAD_ERR_NO_CONTROLLER:
        memory->Fail(FLAG_NO_CONTROLLER);
        break;
    }
}

void* CRemoteMemory::Run(void*) {
    while (true) {
        OSMessage message;
        OSReceiveMessage(&sQueue, &message, OS_MESSAGE_BLOCK);
        u32 command = reinterpret_cast<u32>(message);
        int channel = static_cast<u16>(command);
        switch (command >> 16) {
        case COMMAND_CONNECTION: {
            long result = sConnectionResults[channel];
            CRemoteMemory* memory = spMemories[channel];
            if (result != 0 && result == WPAD_ERR_NO_CONTROLLER) {
                memory->flags_ |= FLAG_CONNECTION_CHANGED;
            }
            break;
        }
        case COMMAND_FINISH_READING:
            FinishReading(channel, sResults[channel]);
            break;
        case COMMAND_READ_BACK: {
            CRemoteMemory* memory = spMemories[channel];
            switch (sResults[channel]) {
            case WPAD_ERR_NONE:
                memory->errorCount_ = 0;
                ReadBack(channel);
                break;
            case WPAD_ERR_BUSY:
            case WPAD_ERR_TRANSFER:
                if (++memory->errorCount_ < RETRY_COUNT) {
                    SendLater(&sAlarms[channel + 1], MakeMessage(COMMAND_WRITE_AGAIN, channel), RETRY_TIME);
                } else {
                    memory->Fail(FLAG_FATAL_ERROR);
                }
                break;
            case WPAD_ERR_NO_CONTROLLER:
            default:
                memory->Fail(FLAG_NO_CONTROLLER);
                break;
            }
            break;
        }
        case COMMAND_FINISH_WRITING:
            FinishWriting(channel, sResults[channel]);
            break;
        case COMMAND_READ_AGAIN:
            Read(channel);
            break;
        case COMMAND_WRITE_AGAIN:
            WriteBlock(channel);
            break;
        case COMMAND_READ_BACK_AGAIN:
            ReadBack(channel);
            break;
        case COMMAND_STOP:
            return NULL;
        }
    }
}

namespace {

void OnAlarm(OSAlarm* alarm, OSContext*) {
    OSSendMessage(&sQueue, OSGetAlarmUserData(alarm), OS_MESSAGE_NOBLOCK);
}

void OnConnection(s32 channel, s32 result) {
    sConnectionResults[channel] = result;
    OSSendMessage(&sQueue, MakeMessage(COMMAND_CONNECTION, static_cast<u16>(channel)), OS_MESSAGE_NOBLOCK);
}

void OnRead(s32 channel, s32 result) {
    sResults[channel] = result;
    OSSendMessage(&sQueue, MakeMessage(COMMAND_FINISH_READING, static_cast<u16>(channel)), OS_MESSAGE_NOBLOCK);
}

void OnWrite(s32 channel, s32 result) {
    sResults[channel] = result;
    OSSendMessage(&sQueue, MakeMessage(COMMAND_READ_BACK, static_cast<u16>(channel)), OS_MESSAGE_NOBLOCK);
}

void OnReadBack(s32 channel, s32 result) {
    sResults[channel] = result;
    OSSendMessage(&sQueue, MakeMessage(COMMAND_FINISH_WRITING, static_cast<u16>(channel)), OS_MESSAGE_NOBLOCK);
}

} // namespace

void InitRemoteMemory() {
    spStack = static_cast<u8*>(Memory::AllocFromMEM1(STACK_SIZE, 32));
    OSInitMessageQueue(&sQueue, sMessages, sizeof(sMessages) / sizeof(sMessages[0]));
    OSCreateThread(&sThread, CRemoteMemory::Run, NULL, spStack + STACK_SIZE, STACK_SIZE, 0, 0);
    OSResumeThread(&sThread);
    sIsReady = true;
    memset(sAlarms, 0, sizeof(sAlarms));
}

void ShutdownRemoteMemory() {
    OSSendMessage(&sQueue, MakeMessage(COMMAND_STOP, 0xFFFF), OS_MESSAGE_NOBLOCK);
    void* result;
    OSJoinThread(&sThread, &result);
    Memory::Free(spStack);
    spStack = NULL;
    sIsReady = false;
}

CRemoteMemory::CRemoteMemory(int channel, COyaInfo* owner)
    : flags_(0), owner_(owner), channel_(channel), box_(CPiiBox::TYPE_REMOTE, TOY_COUNT) {
    int index = channel_;
    spMemories[index] = this;
    toys_.clear();
    Pad::SetConnectCallback(index, OnConnection);
}

CRemoteMemory::~CRemoteMemory() {
    int channel = channel_;
    Pad::SetConnectCallback(channel, NULL);
    spMemories[channel] = NULL;
}

void CRemoteMemory::Update() {
    flags_ &= ~FLAG_ABORTED;
    if ((flags_ & (FLAG_HAS_DATA | FLAG_NO_DATA)) != 0 &&
        (flags_ & (FLAG_CONNECTION_CHANGED | FLAG_NO_CONTROLLER | FLAG_READ_AGAIN)) == 0) {
        return;
    }
    if ((flags_ & FLAG_CONNECTION_CHANGED) != 0) {
        flags_ &= ~(FLAG_FATAL_ERROR | FLAG_NO_CONTROLLER);
    }

    int channel = channel_;
    u16* title;
    s32 result = WPADGetGameTitleUtf16(channel, &title);
    const wchar_t* gameTitle = GetMessageOrEmpty(1);
    if (result != WPAD_ERR_NONE || wcsncmp(reinterpret_cast<wchar_t*>(title), gameTitle, 16) != 0) {
        if (result == WPAD_ERR_NONE) {
            SetState(FLAG_NO_DATA | FLAG_OF_OTHER_GAME);
        } else {
            SetState(FLAG_NO_DATA);
            if (result != WPAD_ERR_NO_CONTROLLER) {
                ReadAgainLater();
            }
        }
    } else {
        flags_ = (flags_ | FLAG_BUSY) & ~FLAG_NO_CONTROLLER;
        badDataCount_ = 0;
        errorCount_ = 0;
        Read(channel);
    }
}

__declspec(noinline) void CRemoteMemory::Read(int channel) {
    CRemoteMemory* memory = spMemories[channel];
    switch (WPADReadGameData(channel, sBuffers[channel], sizeof(sBuffers[channel]), 0, OnRead)) {
    case WPAD_ERR_NONE:
    case WPAD_ERR_BUSY:
        break;
    case WPAD_ERR_NOPERM:
        memory->SetState(FLAG_NO_DATA | FLAG_OF_OTHER_GAME);
        memory->ReadAgainLater();
        break;
    case WPAD_ERR_BROKEN:
        memory->SetState(FLAG_NO_DATA | FLAG_LOCKED);
        memory->ReadAgainLater();
        break;
    case WPAD_ERR_NO_CONTROLLER:
        memory->SetState(FLAG_NO_DATA);
        memory->flags_ |= FLAG_NO_CONTROLLER;
        break;
    }
}

void CRemoteMemory::FinishReading(int channel, long result) {
    CRemoteMemory* memory = spMemories[channel];
    switch (result) {
    case WPAD_ERR_NONE: {
        u32 block = FindNewestBlock(sBuffers[channel]);
        if (block == NO_BLOCK) {
            if (++memory->badDataCount_ < RETRY_COUNT) {
                memory->errorCount_ = 0;
                Read(channel);
            } else {
                memory->flags_ &= ~(FLAG_CONNECTION_CHANGED | FLAG_READ_AGAIN);
                memory->SetState(FLAG_NO_DATA | FLAG_LOCKED);
            }
        } else {
            bool isNew = true;
            if (memory->HasData()) {
                isNew = memcmp(&sBuffers[channel][block], &sBlocks[channel][block], 540) != 0;
                if (isNew) {
                    memory->flags_ = (memory->flags_ | FLAG_ABORTED) & ~FLAG_BOX_READY;
                }
            }
            if (isNew) {
                memcpy(sBlocks[channel], sBuffers[channel], sizeof(sBlocks[channel]));
                memory->currentBlock_ = block;
            }
            memory->flags_ &= ~(FLAG_CONNECTION_CHANGED | FLAG_READ_AGAIN);
            memory->SetState(FLAG_HAS_DATA);
        }
        break;
    }
    case WPAD_ERR_BUSY:
    case WPAD_ERR_TRANSFER:
        if (++memory->errorCount_ < RETRY_COUNT) {
            SendLater(&sAlarms[channel + 1], MakeMessage(COMMAND_READ_AGAIN, static_cast<u16>(channel)), RETRY_TIME);
        } else {
            memory->flags_ &= ~(FLAG_CONNECTION_CHANGED | FLAG_READ_AGAIN);
            memory->SetState(FLAG_NO_DATA);
            memory->flags_ |= FLAG_FATAL_ERROR;
        }
        break;
    case WPAD_ERR_NO_CONTROLLER:
        memory->SetState(FLAG_NO_DATA);
        memory->flags_ |= FLAG_NO_CONTROLLER;
        break;
    case WPAD_ERR_BROKEN:
        memory->SetState(FLAG_NO_DATA | FLAG_LOCKED);
        break;
    case WPAD_ERR_INVALID:
        break;
    }
}

CPiiBox* CRemoteMemory::GetBox() {
    if (!IsGameFlagSet(3)) {
        return &sEmptyBox;
    }

    if ((flags_ & (FLAG_HAS_DATA | FLAG_BOX_READY)) == FLAG_HAS_DATA) {
        box_.Clear();
        const Block& block = sBlocks[channel_][currentBlock_];
        for (int i = 0; i < TOY_COUNT; i++) {
            const SavedToy& saved = block.toys[i];
            if (saved.species != 0) {
                std::tr1::shared_ptr<CPiiPersonalData> toy = CreateToy(owner_, saved);
                box_.AddToy(toy);
            }
        }
        box_.RunInitScripts(false, CreateScriptEnvironment());
        toys_ = box_.GetToys();
        flags_ |= FLAG_BOX_READY;
    } else if ((flags_ & (FLAG_NO_DATA | FLAG_BOX_READY)) == FLAG_NO_DATA) {
        box_.Clear();
        toys_.clear();
        flags_ |= FLAG_BOX_READY;
    } else if ((flags_ & FLAG_WRITTEN) != 0) {
        box_.Clear();
        for (CPiiBox::ToyList::const_iterator it = toys_.begin(); it != toys_.end(); ++it) {
            box_.AddToy(*it);
        }
        flags_ = (flags_ & ~FLAG_WRITTEN) | FLAG_HAS_DATA | FLAG_BOX_READY;
    }
    return &box_;
}

void CRemoteMemory::AddToy(const std::tr1::shared_ptr<CPiiPersonalData>& toy) {
    toys_.push_back(toy);
}

void CRemoteMemory::RemoveToy(const std::tr1::shared_ptr<CPiiPersonalData>& toy) {
    for (CPiiBox::ToyList::iterator it = toys_.begin(); it != toys_.end(); ++it) {
        if (*it == toy) {
            toys_.erase(it);
            break;
        }
    }
}

void CRemoteMemory::Write(int mode) {
    writeMode_ = mode;
    flags_ = (flags_ | FLAG_BUSY) & ~FLAG_NO_CONTROLLER;
    int channel = channel_;
    badDataCount_ = 0;
    errorCount_ = 0;
    int block = currentBlock_ == NO_BLOCK ? 0 : (currentBlock_ + 1) % BLOCK_COUNT;

    if (writeMode_ != 2) {
        u8 generation = sBlocks[channel][(block - 1) & 1].generation;
        if (block == 0) {
            generation = (generation + 1) & 1;
        }

        Block* buffer = sBuffers[channel];
        buffer->magic = MAGIC;
        buffer->version = 0;
        buffer->format = 1;
        buffer->generation = generation;
        CPiiBox::ToyList::iterator it = toys_.begin();
        for (int i = 0; i < TOY_COUNT; i++) {
            SavedToy& saved = buffer->toys[i];
            if (it != toys_.end()) {
                (*it)->Save(saved);
                ++it;
            } else {
                saved.species = 0;
            }
        }
        buffer->checksum = OSCalcCRC32(reinterpret_cast<const u8*>(buffer), offsetof(Block, checksum));
        WPADSetGameTitleUtf16(reinterpret_cast<const u16*>(GetMessageOrEmpty(1)));
    }

    if (writeMode_ == 0 || writeMode_ == 1) {
        transferOffset_ = 0;
        transferSize_ = offsetof(Block, checksum);
    } else {
        transferOffset_ = offsetof(Block, checksum);
        transferSize_ = sizeof(u32);
    }
    blockOffset_ = block * sizeof(Block);
    WriteBlock(channel);
}

void CRemoteMemory::FinishWriting(int channel, long result) {
    CRemoteMemory* memory = spMemories[channel];
    bool isDone = false;
    switch (result) {
    case WPAD_ERR_NONE: {
        u16 offset = memory->transferOffset_;
        u16 size = memory->transferSize_;
        u8* written = reinterpret_cast<u8*>(sBuffers[channel]) + offset;
        if (memcmp(written, written + sizeof(Block), size) != 0) {
            if (++memory->badDataCount_ < RETRY_COUNT) {
                memory->errorCount_ = 0;
                WriteBlock(channel);
            } else {
                memory->Fail(FLAG_FATAL_ERROR);
            }
        } else if (memory->writeMode_ == 1) {
            memory->flags_ &= ~FLAG_BUSY;
        } else if (offset == 0) {
            // The checksum is the last thing to write: without it, the block is not valid
            memory->transferOffset_ = size;
            memory->transferSize_ = sizeof(u32);
            memory->badDataCount_ = 0;
            memory->errorCount_ = 0;
            WriteBlock(channel);
        } else {
            isDone = true;
        }
        break;
    }
    case WPAD_ERR_BUSY:
    case WPAD_ERR_TRANSFER:
        if (++memory->errorCount_ < RETRY_COUNT) {
            SendLater(&sAlarms[channel + 1], MakeMessage(COMMAND_READ_BACK_AGAIN, static_cast<u16>(channel)),
                      RETRY_TIME);
        } else if (memory->transferOffset_ == 0) {
            memory->Fail(FLAG_FATAL_ERROR);
        } else {
            isDone = true;
        }
        break;
    case WPAD_ERR_INVALID:
    default:
        memory->Fail(FLAG_FATAL_ERROR);
        break;
    case WPAD_ERR_NO_CONTROLLER:
        if (memory->transferOffset_ == 0) {
            memory->Fail(FLAG_NO_CONTROLLER);
        } else {
            isDone = true;
        }
        break;
    }

    if (isDone) {
        memcpy(reinterpret_cast<u8*>(sBlocks[channel]) + memory->blockOffset_, sBuffers[channel], 540);
        memory->currentBlock_ = memory->currentBlock_ == NO_BLOCK ? 0 : (memory->currentBlock_ + 1) % BLOCK_COUNT;
        memory->flags_ = (memory->flags_ & ~(FLAG_BUSY | FLAG_NO_DATA | FLAG_OF_OTHER_GAME | FLAG_LOCKED | FLAG_READ_AGAIN)) |
                         FLAG_HAS_DATA | FLAG_BOX_READY | FLAG_WRITTEN;
    }
}

void CRemoteMemory::Wait(bool) {
    while (true) {
        for (int i = 0; i <= 300; i++) {
            if (!IsBusy()) {
                return;
            }
            CFiber::Yield();
        }
    }
}
