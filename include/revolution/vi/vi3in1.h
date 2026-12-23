#ifndef REVOLUTION_VI_VI3IN1_H
#define REVOLUTION_VI_VI3IN1_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VI_GAMMA_1_0 10

// Encoder settings waiting to be sent by the retrace handler
#define VDAC_CGMS (1 << 0)
#define VDAC_WSS (1 << 1)
#define VDAC_CLOSED_CAPTION (1 << 2)
#define VDAC_MACROVISION (1 << 3)
#define VDAC_GAMMA (1 << 4)
#define VDAC_TRAP_FILTER (1 << 5)
#define VDAC_RGB_OVERDRIVE (1 << 6)
#define VDAC_RGB_MODE (1 << 7)

extern volatile u32 Vdac_Flag_Changed;

void VISetWSS(u8 aspect, u8 enhanced, u8 subtitle, u8 reserved);
void VISetClosedCaption(u8 cc1, u8 cc2, u8 cc3, u8 cc4);
void VISetTrapFilter(u8 enable);
void VISetRGBOverDrive(u32 level);
void VISetRGBModeImm(void);

void __VISetYUVSEL(u8 component);
void __VISetFilter4EURGB60(u8 enable);
void __VISetCGMS(void);
void __VISetWSS(void);
void __VISetClosedCaption(void);
void __VISetMacrovision(void);
void __VISetGamma1_0(void);
void __VISetGamma(void);
void __VISetTrapFilter(void);
void __VISetRGBOverDrive(void);
void __VISetRGBModeImm(void);
void __VISetRevolutionModeSimple(void);

#ifdef __cplusplus
}
#endif

#endif
