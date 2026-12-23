#include "revolution/ax/AXInternal.h"
#include "revolution/os/OSCache.h"

// One list is written while the DSP runs the other
#define NUM_LISTS 2

#define COMPRESSOR_THRESHOLD 0x8000
#define COMPRESSOR_RELEASE_FRAMES 10

// Commands that the program of the DSP understands
enum {
    COMMAND_SETUP,
    COMMAND_ADD_TO_LR,
    COMMAND_SUBTRACT_TO_LR,
    COMMAND_ADD_SUBTRACT_TO_LR,
    COMMAND_PROCESS_VOICES,
    COMMAND_MIX_AUX_A,
    COMMAND_MIX_AUX_B,
    COMMAND_MIX_AUX_C,
    COMMAND_MIX_AUX_A_DPL2,
    COMMAND_MIX_AUX_B_DPL2,
    COMMAND_COMPRESSOR,
    COMMAND_OUTPUT,
    COMMAND_OUTPUT_DPL2,
    COMMAND_OUTPUT_REMOTES,
    COMMAND_END,
};

static u32 __AXCommandListPosition;
static u16* __AXClWrite;
u32 __AXClMode;
static u32 __AXCommandListCycles;
static u8 __AXCommandList[NUM_LISTS][AX_COMMAND_LIST_SIZE];
static BOOL __AXCompressor;
static const u16* sCompressorTable;
static u16 sCompressorReleaseFrames;
static volatile u16 __AXMasterVolume;
static u16 __AXAuxAVolume;
static u16 __AXAuxBVolume;
static u16 __AXAuxCVolume;

u32 __AXGetCommandListCycles(void) {
    return __AXCommandListCycles;
}

// Returns the list that is ready and starts another
void* __AXGetCommandListAddress(void) {
    void* list = __AXCommandList[__AXCommandListPosition];

    __AXCommandListPosition++;
    __AXCommandListPosition %= NUM_LISTS;
    __AXClWrite = (u16*)__AXCommandList[__AXCommandListPosition];
    return list;
}

static inline void Write(u16 value) {
    *__AXClWrite = value;
    __AXClWrite++;
}

// A macro, because an inline function would load the address only once
#define WRITE_ADDRESS(address) \
    do { \
        Write((u32)(address) >> 16); \
        Write((u32)(address)); \
    } while (0)

// Writes the commands of a frame and adds up the time that the DSP takes for them
void __AXNextFrame(void* surround, void* leftRight, void* remotes) {
    void* address;
    void* list;

    __AXCommandListCycles = 7811;
    list = __AXClWrite;

    address = __AXGetStudio();
    Write(COMMAND_SETUP);
    WRITE_ADDRESS(address);
    __AXCommandListCycles += 4126;

    switch (__AXClMode) {
        case AX_MODE_STEREO:
            Write(COMMAND_ADD_TO_LR);
            WRITE_ADDRESS(surround);
            __AXCommandListCycles += 733;
            break;
        case AX_MODE_SURROUND:
            Write(COMMAND_SUBTRACT_TO_LR);
            WRITE_ADDRESS(surround);
            __AXCommandListCycles += 829;
            break;
        case AX_MODE_DPL2:
            Write(COMMAND_ADD_SUBTRACT_TO_LR);
            WRITE_ADDRESS(surround);
            __AXCommandListCycles += 925;
            break;
    }

    address = __AXGetPBs();
    Write(COMMAND_PROCESS_VOICES);
    WRITE_ADDRESS(address);

    if (__AXClMode == AX_MODE_DPL2) {
        __AXGetAuxAInput(&address);
        if (address != NULL) {
            Write(COMMAND_MIX_AUX_A_DPL2);
            Write(__AXAuxAVolume);
            WRITE_ADDRESS(address);
            __AXGetAuxAInputDpl2(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxAOutput(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxAOutputDpl2R(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxAOutputDpl2Ls(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxAOutputDpl2Rs(&address);
            WRITE_ADDRESS(address);
            __AXCommandListCycles += 3036;
        }

        __AXGetAuxBInput(&address);
        if (address != NULL) {
            Write(COMMAND_MIX_AUX_B_DPL2);
            Write(__AXAuxBVolume);
            WRITE_ADDRESS(address);
            __AXGetAuxBInputDpl2(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxBOutput(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxBOutputDpl2R(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxBOutputDpl2Ls(&address);
            WRITE_ADDRESS(address);
            __AXGetAuxBOutputDpl2Rs(&address);
            WRITE_ADDRESS(address);
            __AXCommandListCycles += 3036;
        }
    } else {
        __AXGetAuxAInput(&address);
        if (address != NULL) {
            Write(COMMAND_MIX_AUX_A);
            Write(__AXAuxAVolume);
            WRITE_ADDRESS(address);
            __AXGetAuxAOutput(&address);
            WRITE_ADDRESS(address);
            __AXCommandListCycles += 2235;
        }

        __AXGetAuxBInput(&address);
        if (address != NULL) {
            Write(COMMAND_MIX_AUX_B);
            Write(__AXAuxBVolume);
            WRITE_ADDRESS(address);
            __AXGetAuxBOutput(&address);
            WRITE_ADDRESS(address);
            __AXCommandListCycles += 2235;
        }

        __AXGetAuxCInput(&address);
        if (address != NULL) {
            Write(COMMAND_MIX_AUX_C);
            Write(__AXAuxCVolume);
            WRITE_ADDRESS(address);
            __AXGetAuxCOutput(&address);
            WRITE_ADDRESS(address);
            __AXCommandListCycles += 2235;
        }
    }

    if (__AXCompressor) {
        Write(COMMAND_COMPRESSOR);
        Write(COMPRESSOR_THRESHOLD);
        Write(sCompressorReleaseFrames);
        WRITE_ADDRESS(sCompressorTable);
        __AXCommandListCycles += 1850;
    }

    Write(COMMAND_OUTPUT_REMOTES);
    WRITE_ADDRESS(((u32*)remotes)[0]);
    WRITE_ADDRESS(((u32*)remotes)[1]);
    WRITE_ADDRESS(((u32*)remotes)[2]);
    WRITE_ADDRESS(((u32*)remotes)[3]);
    __AXCommandListCycles += 409;

    if (__AXClMode == AX_MODE_DPL2) {
        Write(COMMAND_OUTPUT_DPL2);
        Write(__AXMasterVolume);
        WRITE_ADDRESS(surround);
        WRITE_ADDRESS(leftRight);
        __AXCommandListCycles += 1195;
    } else {
        Write(COMMAND_OUTPUT);
        Write(__AXMasterVolume);
        WRITE_ADDRESS(surround);
        WRITE_ADDRESS(leftRight);
        __AXCommandListCycles += 1172;
    }

    Write(COMMAND_END);
    __AXCommandListCycles += 30;

    DCFlushRange(list, AX_COMMAND_LIST_SIZE);
}

void __AXClInit(void) {
    __AXClMode = AX_MODE_STEREO;
    __AXCommandListPosition = 0;
    __AXClWrite = (u16*)__AXCommandList;
    __AXCompressor = TRUE;
    sCompressorTable = __AXCompressorTable;
    sCompressorReleaseFrames = COMPRESSOR_RELEASE_FRAMES;
    __AXAuxCVolume = __AXAuxBVolume = __AXAuxAVolume = __AXMasterVolume = AX_MAX_VOLUME;
}

void AXSetMode(u32 mode) {
    __AXClMode = mode;
}

u16 AXGetAuxAReturnVolume(void) {
    return __AXAuxAVolume;
}

u16 AXGetAuxBReturnVolume(void) {
    return __AXAuxBVolume;
}

u16 AXGetAuxCReturnVolume(void) {
    return __AXAuxCVolume;
}

void AXSetMasterVolume(u16 volume) {
    if (volume > AX_MAX_VOLUME) {
        volume = AX_MAX_VOLUME;
    }
    __AXMasterVolume = volume;
}

void AXSetAuxAReturnVolume(u16 volume) {
    __AXAuxAVolume = volume;
}

void AXSetAuxBReturnVolume(u16 volume) {
    __AXAuxBVolume = volume;
}

void AXSetAuxCReturnVolume(u16 volume) {
    __AXAuxCVolume = volume;
}
