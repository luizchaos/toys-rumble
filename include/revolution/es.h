#ifndef REVOLUTION_ES_H
#define REVOLUTION_ES_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ES_ERR_OK 0
#define ES_ERR_INVALID -1017

#define ES_LIMIT_COUNT 8

typedef struct ESLimit {
    u32 code;
    u32 value;
} ESLimit;

typedef struct ESTicket {
    u8 data[0x2A4];
} ESTicket;

typedef struct ESTicketView {
    u32 version;
    u32 ticketId[2];
    u8 reserved0C[12];
    u8 accessMask[2];
    u8 reserved1A[0x7E];
    ESLimit limits[ES_LIMIT_COUNT];
} ESTicketView;

typedef struct ESTitleMeta {
    u8 signature[0x184];
    u32 systemVersion[2];
    u8 contents[0x4858];
} ESTitleMeta;

typedef struct ESTmdView {
    u8 version;
    u8 reserved01[3];
    u8 systemVersion[8];
    u8 reserved0C[14];
    u8 region[4];
    u8 reserved1E[20];
    u8 driveFlags;
    u8 reserved33[41];
} ESTmdView;

s32 ESP_InitLib(void);
s32 ESP_CloseLib(void);
s32 ESP_LaunchTitle(u64 titleId, ESTicketView* view);
s32 ESP_OpenContentFile(u32 index);
s32 ESP_ReadContentFile(s32 fd, void* dst, u32 size);
s32 ESP_SeekContentFile(s32 fd, s32 offset, u32 whence);
s32 ESP_CloseContentFile(s32 fd);
s32 ESP_GetTicketViews(u64 titleId, ESTicketView* views, u32* count);
s32 ESP_GetTmdView(u64 titleId, ESTmdView* view, u32* size);
s32 ESP_GetTitleId(u64* titleId);
s32 ESP_GetDataDir(u64 titleId, char* path);
s32 ESP_DiGetTicketView(const void* ticket, ESTicketView* view);
s32 ESP_DiGetTmd(ESTitleMeta* tmd, u32* size);
s32 ESP_GetConsumption(u64 ticketId, ESLimit* consumption, u32* count);

#ifdef __cplusplus
}
#endif

#endif
