#include "revolution/os/OSReset.h"
#include "string.h"

#define PAD3_BUTTON_ADDR 0x800030E4
#define PAD3_RESET_BUTTONS 0xEEF

typedef struct RomSection {
    u8* rom;
    u8* ram;
    u32 size;
} RomSection;

typedef struct BssSection {
    u8* ram;
    u32 size;
} BssSection;

extern u8 _stack_addr[];
extern u8 _SDA_BASE_[];
extern u8 _SDA2_BASE_[];
extern RomSection _rom_copy_info[];
extern BssSection _bss_init_info[];

void InitMetroTRK(void);
void InitMetroTRK_BBA(void);
void DBInit(void);
void OSInit(void);
void __init_user(void);
void __flush_cache(void* address, u32 size);
int main(int argc, char** argv);
void exit(int status);

__declspec(section ".init") static void __init_registers(void);
__declspec(section ".init") static void __init_data(void);
extern void __init_hardware(void);

static u8 Debug_BBA;

#pragma section code_type ".init"

void __check_pad3(void) {
    if ((*(u16*)PAD3_BUTTON_ADDR & PAD3_RESET_BUTTONS) == PAD3_RESET_BUTTONS) {
        OSResetSystem(0, 0, FALSE);
    }
}

static void __set_debug_bba(void) {
    Debug_BBA = 1;
}

static u8 __get_debug_bba(void) {
    return Debug_BBA;
}

__declspec(weak) asm void __start(void) {
    nofralloc
    bl __init_registers
    bl __init_hardware
    li r0, -1
    stwu r1, -8(r1)
    stw r0, 4(r1)
    stw r0, 0(r1)
    bl __init_data

    li r0, 0
    lis r6, 0x8000
    addi r6, r6, 0x44
    stw r0, 0(r6)

    lis r6, 0x8000
    addi r6, r6, 0xF4
    lwz r6, 0(r6)
    cmplwi r6, 0
    beq @no_bi2
    lwz r7, 0xC(r6)
    b @check_debug_monitor
@no_bi2:
    lis r5, 0x8000
    addi r5, r5, 0x34
    lwz r5, 0(r5)
    cmplwi r5, 0
    beq @parse_args
    lis r7, 0x8000
    addi r7, r7, 0x30E8
    lwz r7, 0(r7)
@check_debug_monitor:
    li r5, 0
    cmplwi r7, 2
    beq @init_monitor
    cmplwi r7, 3
    li r5, 1
    beq @init_monitor
    cmplwi r7, 4
    bne @parse_args
    li r5, 2
    bl __set_debug_bba
    b @parse_args
@init_monitor:
    lis r6, InitMetroTRK@ha
    addi r6, r6, InitMetroTRK@l
    mtlr r6
    blrl

@parse_args:
    lis r6, 0x8000
    addi r6, r6, 0xF4
    lwz r5, 0(r6)
    cmplwi r5, 0
    beq+ @no_args
    lwz r6, 8(r5)
    cmplwi r6, 0
    beq+ @no_args
    add r6, r5, r6
    lwz r14, 0(r6)
    cmplwi r14, 0
    beq @no_args
    addi r15, r6, 4
    mtctr r14
@relocate_arg:
    addi r6, r6, 4
    lwz r7, 0(r6)
    add r7, r7, r5
    stw r7, 0(r6)
    bdnz @relocate_arg

    lis r5, 0x8000
    addi r5, r5, 0x34
    rlwinm r7, r15, 0, 0, 26
    stw r7, 0(r5)
    lis r5, 0x8000
    addi r5, r5, 0x3110
    rlwinm r7, r15, 0, 0, 26
    stw r7, 0(r5)
    b @init_sdk
@no_args:
    li r14, 0
    li r15, 0

@init_sdk:
    bl DBInit
    bl OSInit
    lis r4, 0x8000
    addi r4, r4, 0x30E6
    lhz r3, 0(r4)
    andi. r5, r3, 0x8000
    beq @check_pad
    andi. r3, r3, 0x7FFF
    cmplwi r3, 1
    bne @check_bba
@check_pad:
    bl __check_pad3
@check_bba:
    bl __get_debug_bba
    cmplwi r3, 1
    bne @run_main
    bl InitMetroTRK_BBA
@run_main:
    bl __init_user
    mr r3, r14
    mr r4, r15
    bl main
    b exit
}

__declspec(section ".init") static asm void __init_registers(void) {
    nofralloc
    li r0, 0
    li r3, 0
    li r4, 0
    li r5, 0
    li r6, 0
    li r7, 0
    li r8, 0
    li r9, 0
    li r10, 0
    li r11, 0
    li r12, 0
    li r14, 0
    li r15, 0
    li r16, 0
    li r17, 0
    li r18, 0
    li r19, 0
    li r20, 0
    li r21, 0
    li r22, 0
    li r23, 0
    li r24, 0
    li r25, 0
    li r26, 0
    li r27, 0
    li r28, 0
    li r29, 0
    li r30, 0
    li r31, 0
    lis r1, _stack_addr@h
    ori r1, r1, _stack_addr@l
    lis r2, _SDA2_BASE_@h
    ori r2, r2, _SDA2_BASE_@l
    lis r13, _SDA_BASE_@h
    ori r13, r13, _SDA_BASE_@l
    blr
}

static void __copy_rom_section(void* dst, const void* src, u32 size) {
    if (size != 0 && dst != src) {
        memcpy(dst, src, size);
        __flush_cache(dst, size);
    }
}

static void __init_bss_section(void* dst, u32 size) {
    if (size != 0) {
        memset(dst, 0, size);
    }
}

__declspec(section ".init") static void __init_data(void) {
    RomSection* rom;
    BssSection* bss;

    rom = _rom_copy_info;
    while (TRUE) {
        if (rom->size == 0) {
            break;
        }
        __copy_rom_section(rom->ram, rom->rom, rom->size);
        rom++;
    }

    bss = _bss_init_info;
    while (TRUE) {
        if (bss->size == 0) {
            break;
        }
        __init_bss_section(bss->ram, bss->size);
        bss++;
    }
}
