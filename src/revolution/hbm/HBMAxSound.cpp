#include "revolution/hbm/HBMAxSound.h"

#include "revolution/ai.h"
#include "revolution/arc.h"
#include "revolution/ax.h"
#include "revolution/hbm/mix.h"
#include "revolution/hbm/seq.h"
#include "revolution/hbm/syn.h"
#include "revolution/os.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSMessage.h"
#include "revolution/os/OSThread.h"
#include <math.h>

const char* SOUND_FILENAME[HBM_SOUND_COUNT] = {
    "midi\\00_home_button.mid",
    "midi\\01_return_app.mid",
    "midi\\02_goto_menu.mid",
    "midi\\03_reset_app.mid",
    "midi\\04_focus.mid",
    "midi\\05_select.mid",
    "midi\\06_cancel.mid",
    "midi\\07_open_controller.mid",
    "midi\\08_close_controller.mid",
    "midi\\09_volume_plus.mid",
    "midi\\10_volume_minus.mid",
    "midi\\11_volume_plus_limit.mid",
    "midi\\12_volume_minus_limit.mid",
    "midi\\13_nothing_done.mid",
    "midi\\14_vibe_on.mid",
    "midi\\15_vibe_off.mid",
    "midi\\16_start_connect_window.mid",
    "midi\\17_connected1.mid",
    "midi\\18_connected2.mid",
    "midi\\19_connected3.mid",
    "midi\\20_connected4.mid",
    "midi\\21_end_connect_window.mid",
    "midi\\22_manual_open.mid",
    "midi\\23_manual_focus.mid",
    "midi\\24_manual_select.mid",
    "midi\\25_manual_scroll.mid",
    "midi\\26_manual_cancel.mid",
    "midi\\27_manual_return_app.mid",
};

// These sounds come one after the other, so they have their own players
#define IS_CURSOR_SOUND(sound)                                                                                         \
    ((sound) == HBM_SOUND_FOCUS || (sound) == HBM_SOUND_MANUAL_FOCUS || (sound) == HBM_SOUND_MANUAL_SCROLL)

namespace {

enum {
    PLAYER_COUNT = 4,
    CURSOR_PLAYER_COUNT = 3,
    MESSAGE_COUNT = 4,
    THREAD_PRIORITY = 4,
    THREAD_STACK_SIZE = 0x4000,
};

enum Message {
    MESSAGE_AUDIO_FRAME = 1,
    MESSAGE_QUIT = 8,
};

// In tenths of a decibel
const s32 MIN_VOLUME = -904;
const s32 MAX_VOLUME = 60;

const char WAVE_TABLE_FILENAME[] = "wt\\HomeButtonSe.wt";
const char SAMPLES_FILENAME[] = "wt\\HomeButtonSe.pcm";

struct Player {
    HBMSEQSEQUENCE sequence;
    bool isInUse;
    Player* next;
    Player* previous;
    int sound;
};

// From the oldest sound to the newest one
struct PlayerList {
    Player* first;
    Player* last;
};

struct SoundWork {
    Player players[PLAYER_COUNT];
    Player cursorPlayers[CURSOR_PLAYER_COUNT];
    PlayerList playing;
    PlayerList cursorPlaying;
    u32 reserved;
    AXFrameCallback oldCallback;
    ARCHandle archive;
    OSThread thread;
    OSMessageQueue queue;
    OSMessage messages[MESSAGE_COUNT];
    void* stack;
    void* waveTable;
    void* samples;
    u8 padding[0x44];
};

SoundWork* sWork;

inline PlayerList* GetPlayerList(int sound) {
    if (IS_CURSOR_SOUND(sound)) {
        return &sWork->cursorPlaying;
    }
    return &sWork->playing;
}

inline void AppendPlayer(PlayerList* list, Player* player) {
    if (list->last == NULL) {
        list->first = player;
        list->last = player;
        player->next = NULL;
        player->previous = NULL;
    } else {
        list->last->next = player;
        player->previous = list->last;
        player->next = NULL;
        list->last = player;
    }
}

inline void RemovePlayer(PlayerList* list, Player* player) {
    if (player->previous == NULL) {
        list->first = player->next;
    } else {
        player->previous->next = player->next;
    }
    if (player->next == NULL) {
        list->last = player->previous;
    } else {
        player->next->previous = player->previous;
    }
    player->next = NULL;
    player->previous = NULL;
}

inline void StopPlayer(Player* player) {
    PlayerList* list = GetPlayerList(player->sound);
    HBMSEQSetState(&player->sequence, HBMSEQ_STATE_STOP);
    HBMSEQRemoveSequence(&player->sequence);
    player->isInUse = false;
    RemovePlayer(list, player);
}

// Frees the players that came to the end
inline void UpdatePlayerList(PlayerList* list) {
    Player* player = list->first;
    while (player != NULL) {
        Player* next = player->next;
        if (player->isInUse && HBMSEQGetState(&player->sequence) == HBMSEQ_STATE_STOP &&
            player->sequence.synth.notes == 0) {
            StopPlayer(player);
        }
        player = next;
    }
}

// Without a free one, stops the oldest sound
Player* GetFreePlayer(int sound) {
    Player* players;
    int count;
    if (IS_CURSOR_SOUND(sound)) {
        players = sWork->cursorPlayers;
        count = CURSOR_PLAYER_COUNT;
    } else {
        players = sWork->players;
        count = PLAYER_COUNT;
    }

    Player* result = NULL;
    for (int i = 0; i < count; i++) {
        if (!players[i].isInUse) {
            result = &players[i];
            result->isInUse = true;
            break;
        }
    }
    if (result == NULL) {
        result = GetPlayerList(sound)->first;
        StopPlayer(result);
        result->isInUse = true;
    }
    return result;
}

void AudioFrameCallback() {
    if (sWork != NULL) {
        OSSendMessage(&sWork->queue, reinterpret_cast<OSMessage>(MESSAGE_AUDIO_FRAME), OS_MESSAGE_NOBLOCK);
        if (sWork->oldCallback != NULL) {
            sWork->oldCallback();
        }
    }
}

void* SoundThread(void*) {
    OSMessage message = NULL;
    while (true) {
        OSReceiveMessage(&sWork->queue, &message, OS_MESSAGE_BLOCK);
        if (reinterpret_cast<u32>(message) == MESSAGE_AUDIO_FRAME) {
            HBMSEQRunAudioFrame();
            HBMSYNRunAudioFrame();
            HBMMIXUpdateSettings();
            if (sWork != NULL) {
                UpdatePlayerList(&sWork->playing);
                UpdatePlayerList(&sWork->cursorPlaying);
            }
        } else if (reinterpret_cast<u32>(message) == MESSAGE_QUIT) {
            break;
        }
    }
    return NULL;
}

} // namespace

namespace homebutton {

void PlaySeq(int sound) {
    ARCFileInfo file;
    void* midi;
    if (ARCOpen(&sWork->archive, SOUND_FILENAME[sound], &file)) {
        midi = ARCGetStartAddrInMem(&file);
    } else {
        midi = NULL;
    }
    if (midi != NULL) {
        Player* player = GetFreePlayer(sound);
        HBMSEQAddSequence(&player->sequence, static_cast<u8*>(midi), static_cast<u8*>(sWork->waveTable),
                          static_cast<u8*>(sWork->samples), NULL);
        HBMSEQSetState(&player->sequence, HBMSEQ_STATE_RUN);
        player->sound = sound;
        AppendPlayer(GetPlayerList(sound), player);
    }
}

void InitAxSound(const void* archive, void* memory, u32 memorySize) {
    if (memorySize < sizeof(SoundWork) + THREAD_STACK_SIZE) {
        return;
    }
    if (!AICheckInit()) {
        AIInit(NULL);
        AXInit();
    }
    HBMMIXInit();
    HBMSYNInit();
    HBMSEQInit();

    SoundWork* work = static_cast<SoundWork*>(memory);
    for (int i = 0; i < PLAYER_COUNT; i++) {
        work->players[i].isInUse = false;
        work->players[i].next = NULL;
        work->players[i].previous = NULL;
    }
    for (int i = 0; i < CURSOR_PLAYER_COUNT; i++) {
        work->cursorPlayers[i].isInUse = false;
        work->cursorPlayers[i].next = NULL;
        work->cursorPlayers[i].previous = NULL;
    }
    work->waveTable = NULL;
    work->samples = NULL;
    work->stack = work + 1;
    work->playing.first = NULL;
    work->playing.last = NULL;
    work->cursorPlaying.first = NULL;
    work->cursorPlaying.last = NULL;
    work->oldCallback = NULL;

    if (!ARCInitHandle(const_cast<void*>(archive), &work->archive)) {
        return;
    }
    ARCFileInfo waveTable;
    if (!ARCOpen(&work->archive, WAVE_TABLE_FILENAME, &waveTable)) {
        return;
    }
    work->waveTable = ARCGetStartAddrInMem(&waveTable);
    ARCFileInfo samples;
    if (!ARCOpen(&work->archive, SAMPLES_FILENAME, &samples)) {
        return;
    }
    work->samples = ARCGetStartAddrInMem(&samples);

    OSInitMessageQueue(&work->queue, work->messages, MESSAGE_COUNT);
    if (!OSCreateThread(&work->thread, SoundThread, NULL,
                        static_cast<u8*>(work->stack) + memorySize - sizeof(SoundWork), memorySize - sizeof(SoundWork),
                        THREAD_PRIORITY, 0)) {
        return;
    }
    sWork = work;
    OSResumeThread(&work->thread);
    BOOL isEnabled = OSDisableInterrupts();
    work->oldCallback = AXRegisterCallback(AudioFrameCallback);
    OSRestoreInterrupts(isEnabled);
}

void ShutdownAxSound() {
    if (sWork == NULL) {
        return;
    }
    StopAllSeq();
    AXRegisterCallback(sWork->oldCallback);
    OSJamMessage(&sWork->queue, reinterpret_cast<OSMessage>(MESSAGE_QUIT), OS_MESSAGE_BLOCK);
    OSJoinThread(&sWork->thread, NULL);
    HBMSEQQuit();
    HBMSYNQuit();
    HBMMIXQuit();
    sWork = NULL;
}

// The thread does all the work
void AxSoundMain() {}

void StopAllSeq() {
    if (sWork == NULL) {
        return;
    }
    for (int i = 0; i < PLAYER_COUNT; i++) {
        Player* player = &sWork->players[i];
        if (player->isInUse) {
            StopPlayer(player);
        }
    }
    for (int i = 0; i < CURSOR_PLAYER_COUNT; i++) {
        Player* player = &sWork->cursorPlayers[i];
        if (player->isInUse) {
            StopPlayer(player);
        }
    }
}

void SetVolumeAllSeq(f32 gain) {
    if (sWork == NULL) {
        return;
    }
    s32 volume;
    if (gain <= 0.0f) {
        volume = MIN_VOLUME;
    } else {
        volume = static_cast<s32>(10.0f * (20.0f * log10f(gain)));
    }
    if (volume > MAX_VOLUME) {
        volume = MAX_VOLUME;
    }
    if (volume < MIN_VOLUME) {
        volume = MIN_VOLUME;
    }
    for (int i = 0; i < PLAYER_COUNT; i++) {
        if (sWork->players[i].isInUse) {
            HBMSEQSetVolume(&sWork->players[i].sequence, volume);
        }
    }
    for (int i = 0; i < CURSOR_PLAYER_COUNT; i++) {
        Player* player = &sWork->cursorPlayers[i];
        if (player->isInUse) {
            HBMSEQSetVolume(&player->sequence, volume);
        }
    }
}

void SetSoundMode(u32 mode) {
    HBMMIXSetSoundMode(mode);
}

} // namespace homebutton
