#ifndef REVOLUTION_NET_H
#define REVOLUTION_NET_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define NET_SHA1_BLOCK_SIZE 64
#define NET_SHA1_DIGEST_SIZE 20

typedef struct NETSHA1Context {
    u32 state[5];
    u8 buffer[NET_SHA1_BLOCK_SIZE];
    u32 bufferLength;
    u32 blockCountLow;
    u32 blockCountHigh;
} NETSHA1Context;

void NETSHA1Init(NETSHA1Context* context);
void NETSHA1Update(NETSHA1Context* context, const void* input, u32 length);
void NETSHA1GetDigest(NETSHA1Context* context, void* digest);

#define NET_ERROR_NOT_READY -4
#define NET_ERROR_BUSY -8

const char* NETGetRexPPCVersionPrintable(void);

s32 NETGetWirelessMacAddress(u8* address); // 6 bytes

#ifdef __cplusplus
}
#endif

#endif
