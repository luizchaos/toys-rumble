#ifndef REVOLUTION_HW_REGS_H
#define REVOLUTION_HW_REGS_H

#include "types.h"

#define HW_REG16(addr) (*(volatile u16*)(addr))
#define HW_REG32(addr) (*(volatile u32*)(addr))

#define VI_REGS ((volatile u16*)0xCC002000)
#define PI_REGS ((volatile u32*)0xCC003000)
#define MEM_REGS ((volatile u16*)0xCC004000)
#define DSP_REGS ((volatile u16*)0xCC005000)
#define DI_REGS ((volatile u32*)0xCD006000)
#define EXI_REGS ((volatile u32*)0xCD006800)
#define AI_REGS ((volatile u32*)0xCD006C00)

#endif
