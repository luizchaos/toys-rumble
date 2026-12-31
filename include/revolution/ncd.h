#ifndef REVOLUTION_NCD_H
#define REVOLUTION_NCD_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NCD_MAC_ADDRESS_SIZE 6

#define NCD_ERROR_OK 0
#define NCD_ERROR_FATAL -1
#define NCD_ERROR_UNKNOWN -2
#define NCD_ERROR_INVALID -3
#define NCD_ERROR_NO_THREAD -5
#define NCD_ERROR_BUSY -8

// The settings of the network
s32 NCDiGetWirelessMacAddress(u8* address);

#ifdef __cplusplus
}
#endif

#endif
