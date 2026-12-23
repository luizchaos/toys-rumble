#include "revolution/hw_regs.h"
#include "revolution/os/OSCache.h"
#include "revolution/os/OSContext.h"
#include "revolution/os/OSError.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSMemory.h"
#include "revolution/os/OSReset.h"

#define OS_PHYSICAL_MEM1_SIZE (*(u32*)0x80003100)
#define OS_SIMULATED_MEM1_SIZE (*(u32*)0x80003104)
#define OS_PHYSICAL_MEM2_SIZE (*(u32*)0x80003118)
#define OS_SIMULATED_MEM2_SIZE (*(u32*)0x8000311C)
#define OS_USABLE_MEM2_END (*(u32*)0x80003120)

#define MEM1_24MB 0x01800000
#define MEM2_64MB 0x04000000
#define MEM2_128MB 0x08000000

#define MEM_PROTECT_ALL 0xFF
#define MEM_INTERRUPT_MASK 0xF0000000
#define MEM_ERROR_INTERRUPT_MASK 0x08000000

#define BAT_CONFIG_MAGIC 0xBA2CF

static BOOL OnShutdown(BOOL final, u32 event);

static OSShutdownFunctionInfo ShutdownFunctionInfo = {OnShutdown, 127, NULL, NULL};

u32 OSGetPhysicalMem2Size(void) {
    return OS_PHYSICAL_MEM2_SIZE;
}

u32 OSGetConsoleSimulatedMem1Size(void) {
    return OS_SIMULATED_MEM1_SIZE;
}

u32 OSGetConsoleSimulatedMem2Size(void) {
    return OS_SIMULATED_MEM2_SIZE;
}

static BOOL OnShutdown(BOOL final, u32 event) {
    if (final) {
        MEM_REGS[8] = MEM_PROTECT_ALL;
        __OSMaskInterrupts(MEM_INTERRUPT_MASK);
    }
    return TRUE;
}

static void MEMIntrruptHandler(__OSInterrupt interrupt, OSContext* context) {
    u32 address;
    u32 cause;

    cause = MEM_REGS[15];
    address = ((MEM_REGS[18] & 0x3FF) << 16) | MEM_REGS[17];
    MEM_REGS[16] = 0;

    if (__OSErrorTable[OS_ERROR_PROTECTION] != NULL) {
        __OSErrorTable[OS_ERROR_PROTECTION](OS_ERROR_PROTECTION, context, cause, address);
        return;
    }

    __OSUnhandledException(OS_ERROR_PROTECTION, context, cause, address);
}

static asm void ConfigMEM1_24MB(void) {
    nofralloc
    li r7, 0x0
    lis r4, 0x0
    addi r4, r4, 0x2
    lis r3, 0x8000
    addi r3, r3, 0x1ff
    lis r6, 0x100
    addi r6, r6, 0x2
    lis r5, 0x8100
    addi r5, r5, 0xff
    isync
    mtspr DBAT0U, r7
    mtspr DBAT0L, r4
    mtspr DBAT0U, r3
    isync
    mtspr IBAT0U, r7
    mtspr IBAT0L, r4
    mtspr IBAT0U, r3
    isync
    mtspr DBAT2U, r7
    mtspr DBAT2L, r6
    mtspr DBAT2U, r5
    isync
    mtspr IBAT2U, r7
    mtspr IBAT2L, r6
    mtspr IBAT2U, r5
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

static asm void ConfigMEM2_52MB(void) {
    nofralloc
    li r7, 0x0
    lis r4, 0x1000
    addi r4, r4, 0x2
    lis r3, 0x9000
    addi r3, r3, 0x3ff
    lis r6, 0x1000
    addi r6, r6, 0x2a
    lis r5, 0xd000
    addi r5, r5, 0x7ff
    isync
    mtspr DBAT4U, r7
    mtspr DBAT4L, r4
    mtspr DBAT4U, r3
    isync
    mtspr IBAT4U, r7
    mtspr IBAT4L, r7
    isync
    mtspr DBAT5U, r7
    mtspr DBAT5L, r6
    mtspr DBAT5U, r5
    isync
    mtspr IBAT5U, r7
    mtspr IBAT5L, r7
    isync
    lis r4, 0x1200
    addi r4, r4, 0x2
    lis r3, 0x9200
    addi r3, r3, 0x1ff
    lis r6, 0x1300
    addi r6, r6, 0x2
    lis r5, 0x9300
    addi r5, r5, 0x7f
    isync
    mtspr DBAT6U, r7
    mtspr DBAT6L, r4
    mtspr DBAT6U, r3
    isync
    mtspr IBAT6U, r7
    mtspr IBAT6L, r7
    isync
    mtspr DBAT7U, r7
    mtspr DBAT7L, r6
    mtspr DBAT7U, r5
    isync
    mtspr IBAT7U, r7
    mtspr IBAT7L, r7
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

static asm void ConfigMEM2_56MB(void) {
    nofralloc
    li r7, 0x0
    lis r4, 0x1000
    addi r4, r4, 0x2
    lis r3, 0x9000
    addi r3, r3, 0x3ff
    lis r6, 0x1000
    addi r6, r6, 0x2a
    lis r5, 0xd000
    addi r5, r5, 0x7ff
    isync
    mtspr DBAT4U, r7
    mtspr DBAT4L, r4
    mtspr DBAT4U, r3
    isync
    mtspr IBAT4U, r7
    mtspr IBAT4L, r7
    isync
    mtspr DBAT5U, r7
    mtspr DBAT5L, r6
    mtspr DBAT5U, r5
    isync
    mtspr IBAT5U, r7
    mtspr IBAT5L, r7
    isync
    lis r4, 0x1200
    addi r4, r4, 0x2
    lis r3, 0x9200
    addi r3, r3, 0x1ff
    lis r6, 0x1300
    addi r6, r6, 0x2
    lis r5, 0x9300
    addi r5, r5, 0xff
    isync
    mtspr DBAT6U, r7
    mtspr DBAT6L, r4
    mtspr DBAT6U, r3
    isync
    mtspr IBAT6U, r7
    mtspr IBAT6L, r7
    isync
    mtspr DBAT7U, r7
    mtspr DBAT7L, r6
    mtspr DBAT7U, r5
    isync
    mtspr IBAT7U, r7
    mtspr IBAT7L, r7
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

static asm void ConfigMEM2_64MB(void) {
    nofralloc
    li r7, 0x0
    lis r4, 0x1000
    addi r4, r4, 0x2
    lis r3, 0x9000
    addi r3, r3, 0x7ff
    lis r6, 0x1000
    addi r6, r6, 0x2a
    lis r5, 0xd000
    addi r5, r5, 0x7ff
    isync
    mtspr DBAT4U, r7
    mtspr DBAT4L, r4
    mtspr DBAT4U, r3
    isync
    mtspr IBAT4U, r7
    mtspr IBAT4L, r7
    isync
    mtspr DBAT5U, r7
    mtspr DBAT5L, r6
    mtspr DBAT5U, r5
    isync
    mtspr IBAT5U, r7
    mtspr IBAT5L, r7
    isync
    mtspr IBAT6U, r7
    mtspr IBAT6L, r7
    isync
    mtspr IBAT7U, r7
    mtspr IBAT7L, r7
    isync
    mtspr DBAT6U, r7
    mtspr DBAT6L, r7
    isync
    mtspr DBAT7U, r7
    mtspr DBAT7L, r7
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

static asm void ConfigMEM2_112MB(void) {
    nofralloc
    li r7, 0x0
    lis r4, 0x1000
    addi r4, r4, 0x2
    lis r3, 0x9000
    addi r3, r3, 0x7ff
    lis r6, 0x1000
    addi r6, r6, 0x2a
    lis r5, 0xd000
    addi r5, r5, 0xfff
    isync
    mtspr DBAT4U, r7
    mtspr DBAT4L, r4
    mtspr DBAT4U, r3
    isync
    mtspr IBAT4U, r7
    mtspr IBAT4L, r7
    isync
    mtspr DBAT5U, r7
    mtspr DBAT5L, r6
    mtspr DBAT5U, r5
    isync
    mtspr IBAT5U, r7
    mtspr IBAT5L, r7
    isync
    lis r4, 0x1400
    addi r4, r4, 0x2
    lis r3, 0x9400
    addi r3, r3, 0x3ff
    lis r6, 0x1600
    addi r6, r6, 0x2
    lis r5, 0x9600
    addi r5, r5, 0x1ff
    isync
    mtspr DBAT6U, r7
    mtspr DBAT6L, r4
    mtspr DBAT6U, r3
    isync
    mtspr IBAT6U, r7
    mtspr IBAT6L, r7
    isync
    mtspr DBAT7U, r7
    mtspr DBAT7L, r6
    mtspr DBAT7U, r5
    isync
    mtspr IBAT7U, r7
    mtspr IBAT7L, r7
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

static asm void ConfigMEM2_128MB(void) {
    nofralloc
    li r7, 0x0
    lis r4, 0x1000
    addi r4, r4, 0x2
    lis r3, 0x9000
    addi r3, r3, 0xfff
    lis r6, 0x1000
    addi r6, r6, 0x2a
    lis r5, 0xd000
    addi r5, r5, 0xfff
    isync
    mtspr DBAT4U, r7
    mtspr DBAT4L, r4
    mtspr DBAT4U, r3
    isync
    mtspr IBAT4U, r7
    mtspr IBAT4L, r7
    isync
    mtspr DBAT5U, r7
    mtspr DBAT5L, r6
    mtspr DBAT5U, r5
    isync
    mtspr IBAT5U, r7
    mtspr IBAT5L, r7
    isync
    mtspr IBAT6U, r7
    mtspr IBAT6L, r7
    isync
    mtspr IBAT7U, r7
    mtspr IBAT7L, r7
    isync
    mtspr DBAT6U, r7
    mtspr DBAT6L, r7
    isync
    mtspr DBAT7U, r7
    mtspr DBAT7L, r7
    isync
    mfmsr r3
    ori r3, r3, 0x30
    mtsrr1 r3
    mflr r3
    mtsrr0 r3
    rfi
}

static asm void RealMode(register void (*config)(void)) {
    nofralloc
    clrlwi config, config, 2
    mtsrr0 config
    mfmsr config
    rlwinm config, config, 0, 28, 25
    mtsrr1 config
    rfi
}

static void BATConfig(u32 magic) {
    u32 simulatedSize;
    u32 usableEnd;

    simulatedSize = OS_SIMULATED_MEM1_SIZE;
    if (simulatedSize < OS_PHYSICAL_MEM1_SIZE && simulatedSize == MEM1_24MB) {
        DCInvalidateRange((void*)0x81800000, MEM1_24MB);
        MEM_REGS[20] = 2;
    }

    if (simulatedSize <= MEM1_24MB) {
        RealMode(ConfigMEM1_24MB);
    }

    simulatedSize = OS_SIMULATED_MEM2_SIZE;
    usableEnd = OS_USABLE_MEM2_END;
    if (simulatedSize <= MEM2_64MB) {
        if (usableEnd <= 0x93400000) {
            RealMode(ConfigMEM2_52MB);
        } else if (usableEnd <= 0x93800000) {
            RealMode(ConfigMEM2_56MB);
        } else {
            RealMode(ConfigMEM2_64MB);
        }
    } else if (simulatedSize <= MEM2_128MB) {
        if (usableEnd <= 0x97000000) {
            RealMode(ConfigMEM2_112MB);
        } else {
            RealMode(ConfigMEM2_128MB);
        }
    }

    while (magic != BAT_CONFIG_MAGIC) {
    }
}

void __OSRestoreMEM1Config(u32 magic) {
    RealMode(ConfigMEM1_24MB);
    while (magic != BAT_CONFIG_MAGIC) {
    }
}

void __OSInitMemoryProtection(void) {
    static BOOL initialized;
    BOOL level;

    if (initialized) {
        return;
    }

    level = OSDisableInterrupts();
    MEM_REGS[16] = 0;
    MEM_REGS[8] = MEM_PROTECT_ALL;
    __OSMaskInterrupts(MEM_INTERRUPT_MASK);
    __OSSetInterruptHandler(0, MEMIntrruptHandler);
    __OSSetInterruptHandler(1, MEMIntrruptHandler);
    __OSSetInterruptHandler(2, MEMIntrruptHandler);
    __OSSetInterruptHandler(3, MEMIntrruptHandler);
    __OSSetInterruptHandler(4, MEMIntrruptHandler);
    OSRegisterShutdownFunction(&ShutdownFunctionInfo);
    BATConfig(BAT_CONFIG_MAGIC);
    __OSUnmaskInterrupts(MEM_ERROR_INTERRUPT_MASK);
    initialized = TRUE;
    OSRestoreInterrupts(level);
}
