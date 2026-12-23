#include "revolution/nand.h"
#include "revolution/os/OSBoot.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSThread.h"
#include "revolution/sc.h"
#include "string.h"

/*
 * SYSCONF layout:
 *   "SCv0", item count, offset of each item plus the end of the last one,
 *   the items, free space, the runtime table and "SCed".
 * The runtime table is only valid in memory. It grows down from the end of the
 * file and keeps, for each SCItemID, where the offset of that item is.
 */
#define CONF_SIZE 0x4000
#define CONF_MIN_SIZE 12
#define CONF_MAGIC "SCv0"
#define CONF_END_MAGIC "SCed"
#define CONF_MAGIC_SIZE 4
#define CONF_COUNT_OFFSET 4
#define CONF_TABLE_OFFSET 6

// An item is a type and name length byte, the name and the data
#define TYPE_BIG_ARRAY 0x20
#define TYPE_ARRAY 0x40
#define TYPE_BYTE 0x60
#define TYPE_SHORT 0x80
#define TYPE_LONG 0xA0
#define TYPE_LONG_LONG 0xC0
#define TYPE_BOOL 0xE0
#define TYPE_MASK 0xE0
#define NAME_LENGTH_MASK 0x1F
#define MAX_NAME_LENGTH 32
#define MAX_ARRAY_SIZE 0x100
#define MAX_BIG_ARRAY_SIZE 0x10000

#define PRODUCT_INFO ((u8*)0x80003800)
#define PRODUCT_INFO_SIZE 0x100

#define RELOAD_FILES 2
#define FILE_CONF 0
#define FILE_PRODUCT_INFO 1

#define CONSOLE_DEVELOPMENT 0x10000000

#define SC_RESULT_ERROR -128

typedef u8 SCType;
typedef void (*SCReloadCallback)(s32 result);

typedef struct ItemName {
    char* name;
    SCItemID id;
} ItemName;

typedef struct SCItem {
    union {
        u8 asU8;
        u16 asU16;
        u32 asU32;
        u64 asU64;
    } integer;
    SCType typeInteger;
    SCType typeByteArray;
    u32 nameLength;
    u32 dataSize;
    char* name;
    u8* data;
    u32 packedSize;
} SCItem;

typedef struct SCControl {
    OSThreadQueue threadQueue;
    NANDFileInfo fileInfo;
    NANDCommandBlock commandBlock;
    union {
        u8 type;
        NANDStatus status;
    } nand;
    u8 step;
    u8 needClose;
    u8 reloadFile;
    SCReloadCallback reloadCallback;
    s32 reloadResult;
    const char* reloadPath[RELOAD_FILES];
    u8* reloadBuffer[RELOAD_FILES];
    u32 reloadExpected[RELOAD_FILES];
    u32 reloadSize[RELOAD_FILES];
    SCFlushCallback flushCallback;
    u32 flushResult;
    u32 flushSize;
} SCControl;

typedef enum FlushStep {
    STEP_GET_FILE_TYPE,
    STEP_GET_FILE_STATUS,
    STEP_DELETE_FILE,
    STEP_GET_DIR_TYPE,
    STEP_CREATE_DIR,
    STEP_CREATE_FILE,
    STEP_OPEN_FILE,
    STEP_WRITE_FILE,
    STEP_CLOSE_FILE,
    STEP_CLOSE_FILE_AFTER_ERROR
} FlushStep;

const char* __SCVersion = "<< RVL_SDK - SC \trelease build: Feb 27 2009 10:05:17 (0x4302_145) >>";

static ItemName NameAndIDTbl[SC_ITEM_COUNT] = {
    {"IPL.CB", SC_ITEM_IPL_COUNTER_BIAS},
    {"IPL.AR", SC_ITEM_IPL_ASPECT_RATIO},
    {"IPL.ARN", SC_ITEM_IPL_AUTORUN_MODE},
    {"IPL.CD", SC_ITEM_IPL_CONFIG_DONE},
    {"IPL.CD2", SC_ITEM_IPL_CONFIG_DONE2},
    {"IPL.DH", SC_ITEM_IPL_DISPLAY_OFFSET_H},
    {"IPL.E60", SC_ITEM_IPL_EURGB60_MODE},
    {"IPL.EULA", SC_ITEM_IPL_EULA},
    {"IPL.FRC", SC_ITEM_IPL_FREE_CHANNEL_COUNT},
    {"IPL.IDL", SC_ITEM_IPL_IDLE_MODE},
    {"IPL.INC", SC_ITEM_IPL_INSTALLED_CHANNEL_COUNT},
    {"IPL.LNG", SC_ITEM_IPL_LANGUAGE},
    {"IPL.NIK", SC_ITEM_IPL_OWNER_NICKNAME},
    {"IPL.PC", SC_ITEM_IPL_PARENTAL_CONTROL},
    {"IPL.PGS", SC_ITEM_IPL_PROGRESSIVE_MODE},
    {"IPL.SSV", SC_ITEM_IPL_SCREEN_SAVER_MODE},
    {"IPL.SADR", SC_ITEM_IPL_SIMPLE_ADDRESS},
    {"IPL.SND", SC_ITEM_IPL_SOUND_MODE},
    {"IPL.UPT", SC_ITEM_IPL_UPDATE_TYPE},
    {"NET.CNF", SC_ITEM_NET_CONFIG},
    {"NET.CTPC", SC_ITEM_NET_CONTENT_RESTRICTION},
    {"NET.PROF", SC_ITEM_NET_PROFILE},
    {"NET.WCPC", SC_ITEM_NET_WC_RESTRICTION},
    {"NET.WCFG", SC_ITEM_NET_WC_FLAGS},
    {"DEV.BTM", SC_ITEM_DEV_BOOT_MODE},
    {"DEV.VIM", SC_ITEM_DEV_VIDEO_MODE},
    {"DEV.CTC", SC_ITEM_DEV_COUNTRY_CODE},
    {"DEV.DSM", SC_ITEM_DEV_DRIVE_SAVING_MODE},
    {"BT.DINF", SC_ITEM_BT_DEVICE_INFO},
    {"BT.CDIF", SC_ITEM_BT_COMPACT_DEVICE_INFO},
    {"BT.SENS", SC_ITEM_BT_DPD_SENSIBILITY},
    {"BT.SPKV", SC_ITEM_BT_SPEAKER_VOLUME},
    {"BT.MOT", SC_ITEM_BT_MOTOR_MODE},
    {"BT.BAR", SC_ITEM_BT_SENSOR_BAR_POSITION},
    {"DVD.CNF", SC_ITEM_DVD_CONFIG},
    {"WWW.RST", SC_ITEM_WWW_RESTRICTION},
    {"IPL.TID", SC_ITEM_IPL_TITLE_ID},
};

static const char ConfDirName[] = "/shared2/sys";
static const char ConfFileName[] = "/shared2/sys/SYSCONF";
static const char ProductInfoFileName[] = "/title/00000001/00000002/data/setting.txt";

static u8 ConfBuf[CONF_SIZE] __attribute__((aligned(32)));
static u8 ConfBufForFlush[CONF_SIZE] __attribute__((aligned(32)));
static u8 Initialized;
static u8 DirtyFlag;
static u8 IsDevKit;
static volatile u8 BgJobStatus = SC_STATUS_OK;
static u32 ItemIDOffsetTblOffset;
static u32 ItemIDMaxPlus1;
static u32 ItemNumTotal;
static u32 ItemRestSize;
static SCControl Control;

static s32 SCReloadConfFileAsync(u8* buffer, u32 size, SCReloadCallback callback);
static void OpenCallbackFromReload(s32 result, NANDCommandBlock* block);
static void ReadCallbackFromReload(s32 result, NANDCommandBlock* block);
static void CloseCallbackFromReload(s32 result, NANDCommandBlock* block);
static void CloseCallbackFromReloadError(s32 result, NANDCommandBlock* block);
static void ErrorFromReload(s32 result);
static void FinishFromReload(void);
static u32 ParseConfBuf(u8* buffer, u32 size);
static BOOL UnpackItem(const u8* packed, SCItem* item);
static void __SCFlushSyncCallback(u32 result);
static void MyNandCallback(s32 result, NANDCommandBlock* block);
static BOOL IsDirty(void);
static void FinishFromFlush(void);
static void ErrorFromFlush(void);

static u8* GetConfBuf(void) {
    return ConfBuf;
}

static u32 GetConfBufSize(void) {
    return sizeof(ConfBuf);
}

static void SetBgJobStatus(u32 status) {
    BgJobStatus = (u8)status;
}

static void ClearConfBuf(u8* buffer) {
    u32 size = GetConfBufSize();

    memset(buffer, 0, size);
    if (size > CONF_MIN_SIZE) {
        memcpy(buffer, CONF_MAGIC, CONF_MAGIC_SIZE);
        memcpy(buffer + (CONF_SIZE - CONF_MAGIC_SIZE), CONF_END_MAGIC, CONF_MAGIC_SIZE);
        *((u16*)buffer + 3) = CONF_TABLE_OFFSET + sizeof(u16);
    }
}

static BOOL ReadBigEndian(const u8* data, const u8* end, u32* result, u32 size) {
    u32 value = 0;

    if (data + size > end) {
        return FALSE;
    }
    while (size) {
        value = (value << 8) | *data;
        data++;
        size--;
    }
    *result = value;
    return TRUE;
}

void SCInit(void) {
    BOOL enabled = OSDisableInterrupts();

    if (Initialized) {
        OSRestoreInterrupts(enabled);
        return;
    }
    Initialized = TRUE;
    SetBgJobStatus(SC_STATUS_BUSY);
    OSRestoreInterrupts(enabled);

    OSRegisterVersion(__SCVersion);
    OSInitThreadQueue(&Control.threadQueue);
    if (OSGetConsoleType() & CONSOLE_DEVELOPMENT) {
        IsDevKit = TRUE;
    }
    if (NANDInit() != NAND_RESULT_OK || SCReloadConfFileAsync(GetConfBuf(), GetConfBufSize(), NULL) != NAND_RESULT_OK) {
        SetBgJobStatus(SC_STATUS_ERROR);
    }
}

static void SetDirtyFlag(void) {
    DirtyFlag = TRUE;
}

static void ClearDirtyFlag(void) {
    DirtyFlag = FALSE;
}

u32 SCCheckStatus(void) {
    BOOL enabled;
    u32 status;

    enabled = OSDisableInterrupts();
    status = BgJobStatus;
    if (status == SC_STATUS_PARSE) {
        SetBgJobStatus(SC_STATUS_BUSY);
        OSRestoreInterrupts(enabled);
        if (ParseConfBuf(Control.reloadBuffer[FILE_CONF], Control.reloadSize[FILE_CONF]) == SC_STATUS_OK) {
            enabled = OSDisableInterrupts();
            if (GetConfBuf() != Control.reloadBuffer[FILE_CONF]) {
                memcpy(GetConfBuf(), Control.reloadBuffer[FILE_CONF], GetConfBufSize());
            }
            ClearDirtyFlag();
            OSRestoreInterrupts(enabled);
        } else {
            enabled = OSDisableInterrupts();
            ClearConfBuf(Control.reloadBuffer[FILE_CONF]);
            ClearDirtyFlag();
            OSRestoreInterrupts(enabled);
        }
        status = SC_STATUS_OK;
        SetBgJobStatus(status);
    } else {
        OSRestoreInterrupts(enabled);
    }
    return status;
}

static s32 SCReloadConfFileAsync(u8* buffer, u32 size, SCReloadCallback callback) {
    u32 i;

    if (size < GetConfBufSize()) {
        return SC_RESULT_ERROR;
    }

    SetBgJobStatus(SC_STATUS_BUSY);
    Control.reloadCallback = callback;
    Control.reloadResult = NAND_RESULT_OK;
    Control.reloadFile = 0;
    for (i = 0; i < RELOAD_FILES; i++) {
        Control.reloadSize[i] = 0;
    }
    Control.reloadPath[FILE_CONF] = ConfFileName;
    Control.reloadPath[FILE_PRODUCT_INFO] = ProductInfoFileName;
    Control.reloadBuffer[FILE_CONF] = buffer;
    Control.reloadBuffer[FILE_PRODUCT_INFO] = PRODUCT_INFO;
    Control.reloadExpected[FILE_CONF] = GetConfBufSize();
    Control.reloadExpected[FILE_PRODUCT_INFO] = PRODUCT_INFO_SIZE;

    ClearConfBuf(buffer);
    ItemIDOffsetTblOffset = 0;
    ItemNumTotal = 0;
    ItemRestSize = 0;

    Control.needClose = FALSE;
    return NANDPrivateOpenAsync(Control.reloadPath[Control.reloadFile], &Control.fileInfo, NAND_ACCESS_READ,
                                OpenCallbackFromReload, &Control.commandBlock);
}

static void OpenCallbackFromReload(s32 result, NANDCommandBlock* block) {
    if (result == NAND_RESULT_OK) {
        Control.needClose = TRUE;
        if (NANDReadAsync(&Control.fileInfo, Control.reloadBuffer[Control.reloadFile],
                          Control.reloadExpected[Control.reloadFile], ReadCallbackFromReload,
                          &Control.commandBlock) == NAND_RESULT_OK) {
            return;
        }
    }
    ErrorFromReload(result);
}

static void ReadCallbackFromReload(s32 result, NANDCommandBlock* block) {
    if (result == Control.reloadExpected[Control.reloadFile]) {
        Control.reloadSize[Control.reloadFile] = (u32)result;
        Control.needClose = FALSE;
        if (NANDCloseAsync(&Control.fileInfo, CloseCallbackFromReload, &Control.commandBlock) == NAND_RESULT_OK) {
            return;
        }
    }
    ErrorFromReload((s32)((result == 0) ? SC_RESULT_ERROR : result));
}

static void CloseCallbackFromReload(s32 result, NANDCommandBlock* block) {
    if (result == NAND_RESULT_OK) {
        FinishFromReload();
        return;
    }
    ErrorFromReload(result);
}

static void FinishFromReload(void) {
    u32 status;

nextFile:
    Control.reloadFile++;
    if (Control.reloadFile < RELOAD_FILES) {
        Control.needClose = FALSE;
        if (NANDPrivateOpenAsync(Control.reloadPath[Control.reloadFile], &Control.fileInfo, NAND_ACCESS_READ,
                                 OpenCallbackFromReload, &Control.commandBlock) == NAND_RESULT_OK) {
            return;
        }
        goto nextFile;
    }

    switch (Control.reloadResult) {
        case NAND_RESULT_OK:
            status = SC_STATUS_PARSE;
            break;
        default:
        case NAND_RESULT_NOEXISTS:
            // Go on with an empty configuration
            ClearConfBuf(Control.reloadBuffer[FILE_CONF]);
            Control.reloadSize[FILE_CONF] = Control.reloadExpected[FILE_CONF];
            status = SC_STATUS_PARSE;
            break;
    }

    PRODUCT_INFO[PRODUCT_INFO_SIZE - 1] = '\0';
    if (Control.reloadCallback) {
        Control.reloadCallback(Control.reloadResult);
        Control.reloadCallback = NULL;
    }
    SetBgJobStatus(status);
}

static void ErrorFromReload(s32 result) {
    if (Control.reloadFile == FILE_CONF) {
        Control.reloadResult = result;
    }
    Control.reloadSize[Control.reloadFile] = 0;
    if (Control.needClose) {
        if (NANDCloseAsync(&Control.fileInfo, CloseCallbackFromReloadError, &Control.commandBlock) == NAND_RESULT_OK) {
            return;
        }
    }
    FinishFromReload();
}

static void CloseCallbackFromReloadError(s32 result, NANDCommandBlock* block) {
    FinishFromReload();
}

static u32 ParseConfBuf(u8* buffer, u32 size) {
    u8 *top, *end;
    u32 count, i;
    SCItem item;
    u32 offset;
    u16* offsets;
    u16* runtime;
    u32 restSize;
    ItemName* entry = NameAndIDTbl;
    ItemName* lastEntry;
    char* name;

    if (size < CONF_MIN_SIZE || size > GetConfBufSize()) {
        goto error;
    }
    top = buffer;
    end = buffer + size - CONF_MAGIC_SIZE;
    ItemIDMaxPlus1 = SC_ITEM_COUNT;

    if (memcmp(buffer, CONF_MAGIC, CONF_MAGIC_SIZE) || memcmp(end, CONF_END_MAGIC, CONF_MAGIC_SIZE)) {
        goto error;
    }
    buffer += CONF_MAGIC_SIZE;

    if (size < GetConfBufSize()) {
        u32 growth = GetConfBufSize() - size;

        memset(end, 0, growth);
        end += growth;
        memcpy(end, CONF_END_MAGIC, CONF_MAGIC_SIZE);
    }

    if (ReadBigEndian(buffer, end, &count, sizeof(u16)) == FALSE) {
        goto error;
    }
    buffer += sizeof(u16);
    offsets = (u16*)buffer;

    // The items must follow each other without gaps
    offset = (u8*)(offsets + count + 1) - top;
    for (i = 0; i < count; i++) {
        if (offset > size || (u8*)&offsets[i] - top > size) {
            goto error;
        }
        if (offset != offsets[i] || UnpackItem(top + offset, &item) == FALSE) {
            goto error;
        }
        offset += item.packedSize;
    }
    if (offset > size) {
        goto error;
    }
    if (offset != offsets[i]) {
        goto error;
    }

    runtime = (u16*)(end - sizeof(u16) * (SC_ITEM_COUNT - 1));
    if ((u8*)(top + offset) > (u8*)runtime) {
        goto error;
    }
    restSize = (u32)((u8*)runtime - (u8*)(top + offset));
    memset(runtime, 0, (u32)(end - (u8*)runtime));

    runtime = (u16*)(end - sizeof(u16));
    lastEntry = entry + ItemIDMaxPlus1;
    while (entry < lastEntry && (name = entry->name) != NULL) {
        u32 length;
        u8* packed;

        length = strlen(name);
        for (i = 0; i < count; i++) {
            packed = top + offsets[i];
            if (length == (u32)((*packed & NAME_LENGTH_MASK) + 1) &&
                memcmp(name, packed + sizeof(SCType), length) == 0) {
                runtime[-entry->id] = (u16)((u8*)&offsets[i] - top);
                break;
            }
        }
        entry++;
    }

    ItemIDOffsetTblOffset = (u32)((u8*)runtime - top);
    ItemNumTotal = count;
    ItemRestSize = restSize;
    return SC_STATUS_OK;

error:
    return SC_STATUS_ERROR;
}

static BOOL UnpackItem(const u8* packed, SCItem* item) {
    SCType type;

    memset(item, 0, sizeof(SCItem));
    type = (u8)(*packed & TYPE_MASK);
    item->name = (char*)(packed + sizeof(SCType));
    item->nameLength = (u32)((*packed & NAME_LENGTH_MASK) + 1);
    item->data = (u8*)(packed + sizeof(SCType) + item->nameLength);

    switch (type) {
        case TYPE_BYTE:
        case TYPE_BOOL:
            item->dataSize = sizeof(u8);
            break;
        case TYPE_SHORT:
            item->dataSize = sizeof(u16);
            break;
        case TYPE_LONG:
            item->dataSize = sizeof(u32);
            break;
        case TYPE_LONG_LONG:
            item->dataSize = sizeof(u64);
            break;
        case TYPE_ARRAY:
            item->dataSize = (u32)(*item->data + 1);
            item->data++;
            item->packedSize++;
            break;
        case TYPE_BIG_ARRAY:
            item->dataSize = (u32)(((*item->data << 8) | *(item->data + 1)) + 1);
            item->data += 2;
            item->packedSize += 2;
            break;
        default:
            goto error;
    }

    if (type == TYPE_ARRAY || type == TYPE_BIG_ARRAY) {
        item->typeByteArray = TYPE_ARRAY;
    } else {
        item->typeInteger = type;
        memcpy(&item->integer, item->data, item->dataSize);
    }
    item->packedSize += sizeof(SCType) + item->nameLength + item->dataSize;

error:
    return item->dataSize != 0;
}

static BOOL FindItemByID(SCItemID id, SCItem* item) {
    u8* conf = GetConfBuf();
    u16* runtime;

    if (id < ItemIDMaxPlus1 && ItemIDOffsetTblOffset != 0) {
        runtime = (u16*)(conf + ItemIDOffsetTblOffset);
        if (runtime[-id] != 0) {
            return UnpackItem(conf + *(u16*)(conf + runtime[-id]), item);
        }
    }
    return FALSE;
}

static void DeleteItemByID(SCItemID id) {
    u8* conf = GetConfBuf();
    u32 target, freeSpace, moveSize, shrinkSize, i;
    u16 *runtime, *offsets, *targetOffset, *endOffset, *offset;

    if (id < ItemIDMaxPlus1 && ItemIDOffsetTblOffset != 0) {
        runtime = (u16*)(conf + ItemIDOffsetTblOffset);
        target = runtime[-id];
        if (target != 0 && ItemNumTotal != 0) {
            offsets = (u16*)(conf + CONF_TABLE_OFFSET);
            targetOffset = (u16*)(conf + target);
            endOffset = offsets + ItemNumTotal;
            freeSpace = *endOffset;
            shrinkSize = sizeof(u16) + (targetOffset[1] - targetOffset[0]);

            // Take the offset out of the table
            moveSize = *targetOffset - (target + sizeof(u16));
            memmove(conf + target, conf + target + sizeof(u16), moveSize);
            for (offset = endOffset - 1; offset >= offsets; offset--) {
                if (offset < targetOffset) {
                    *offset -= sizeof(u16);
                } else {
                    *offset -= shrinkSize;
                }
            }

            // Take the item out
            memmove(conf + targetOffset[0], conf + (targetOffset[0] + shrinkSize),
                    freeSpace - (targetOffset[0] + shrinkSize));
            memset(conf + (freeSpace - shrinkSize), 0, shrinkSize);

            for (i = 0; i < ItemIDMaxPlus1; i++) {
                if (runtime[-i] < target) {
                } else if (runtime[-i] > target) {
                    runtime[-i] -= sizeof(u16);
                } else {
                    runtime[-i] = 0;
                }
            }

            ItemRestSize += shrinkSize;
            ItemNumTotal--;
            *(u16*)(conf + CONF_COUNT_OFFSET) = (u16)ItemNumTotal;
            SetDirtyFlag();
        }
    }
}

static BOOL CreateItemByID(SCItemID id, SCType type, const u8* data, u32 size) {
    u8* conf = GetConfBuf();
    u8* packed;
    u32 nameLength;
    u32 packedSize = sizeof(SCType);
    ItemName* entry = NameAndIDTbl;
    char* name;
    u32 freeSpace;
    u16* runtime;
    u16* offsets;
    u16* endOffset;
    u16* offset;

    if (id < ItemIDMaxPlus1 && data != NULL && ItemNumTotal < 0xFFFF && ItemIDOffsetTblOffset != 0) {
        switch (type) {
            case TYPE_BOOL:
            case TYPE_BYTE:
                size = sizeof(u8);
                break;
            case TYPE_SHORT:
                size = sizeof(u16);
                break;
            case TYPE_LONG:
                size = sizeof(u32);
                break;
            case TYPE_LONG_LONG:
                size = sizeof(u64);
                break;
            case TYPE_ARRAY:
                if (size == 0 || size > MAX_BIG_ARRAY_SIZE) {
                    goto error;
                }
                if (size > MAX_ARRAY_SIZE) {
                    packedSize += 2;
                    type = TYPE_BIG_ARRAY;
                } else {
                    packedSize += 1;
                }
                break;
            default:
                goto error;
        }
        packedSize += size;

        while ((name = entry->name) != NULL) {
            if (entry->id == id) {
                break;
            }
            entry++;
        }
        if (name == NULL) {
            goto error;
        }
        nameLength = strlen(name);
        if (nameLength > MAX_NAME_LENGTH) {
            goto error;
        }
        packedSize += nameLength;
        if (ItemRestSize < sizeof(u16) + packedSize) {
            goto error;
        }

        // Make room for one more offset
        offsets = (u16*)(conf + CONF_TABLE_OFFSET);
        endOffset = offsets + ItemNumTotal;
        freeSpace = *endOffset;
        memmove(conf + (offsets[0] + sizeof(u16)), conf + offsets[0], freeSpace - offsets[0]);
        offset = offsets;
        do {
            *offset += sizeof(u16);
            offset++;
        } while (offset <= endOffset);

        freeSpace = *endOffset;
        packed = conf + freeSpace;
        *packed = (SCType)(type | (nameLength - 1));
        memcpy(packed + sizeof(SCType), name, nameLength);
        packed += sizeof(SCType) + nameLength;
        if (type == TYPE_ARRAY) {
            *packed++ = (u8)(size - 1);
        } else if (type == TYPE_BIG_ARRAY) {
            *packed++ = (u8)((size - 1) >> 8);
            *packed++ = (u8)(size - 1);
        }
        memcpy(packed, data, size);
        packed += size;

        runtime = (u16*)(conf + ItemIDOffsetTblOffset);
        runtime[-id] = (u16)((u8*)endOffset - conf);
        endOffset[1] = (u16)(endOffset[0] + packedSize);

        ItemRestSize -= sizeof(u16) + packedSize;
        ItemNumTotal++;
        *(u16*)(conf + CONF_COUNT_OFFSET) = (u16)ItemNumTotal;
        SetDirtyFlag();
        return TRUE;
    }

error:
    return FALSE;
}

BOOL SCFindByteArrayItem(void* data, u32 size, SCItemID id) {
    SCItem item;
    BOOL success = FALSE;
    BOOL enabled = OSDisableInterrupts();

    if (data != NULL && FindItemByID(id, &item) && item.typeByteArray != 0 && item.dataSize == size) {
        memcpy(data, item.data, size);
        success = TRUE;
    }
    OSRestoreInterrupts(enabled);
    return success;
}

BOOL SCReplaceByteArrayItem(const void* data, u32 size, SCItemID id) {
    SCItem item;
    BOOL success = FALSE;
    BOOL enabled = OSDisableInterrupts();

    if (data != NULL) {
        if (FindItemByID(id, &item)) {
            if (item.typeByteArray != 0 && item.dataSize == size) {
                if (memcmp(item.data, data, size) != 0) {
                    memcpy(item.data, data, size);
                    SetDirtyFlag();
                }
                success = TRUE;
                goto finish;
            } else {
                DeleteItemByID(id);
            }
        }
        success = CreateItemByID(id, TYPE_ARRAY, data, size);
    }

finish:
    OSRestoreInterrupts(enabled);
    return success;
}

static BOOL FindIntegerItem(void* data, SCItemID id, SCType type) {
    SCItem item;
    BOOL success = FALSE;
    BOOL enabled = OSDisableInterrupts();

    if (FindItemByID(id, &item) && item.typeInteger == type) {
        memcpy(data, item.data, item.dataSize);
        success = TRUE;
    }
    OSRestoreInterrupts(enabled);
    return success;
}

static BOOL ReplaceIntegerItem(const void* data, SCItemID id, SCType type) {
    SCItem item;
    BOOL success = FALSE;
    BOOL enabled = OSDisableInterrupts();

    if (FindItemByID(id, &item)) {
        if (item.typeInteger == type) {
            if (memcmp(item.data, data, item.dataSize) != 0) {
                memcpy(item.data, data, item.dataSize);
                SetDirtyFlag();
            }
            success = TRUE;
            goto finish;
        } else {
            DeleteItemByID(id);
        }
    }
    success = CreateItemByID(id, type, data, 0);

finish:
    OSRestoreInterrupts(enabled);
    return success;
}

BOOL SCFindU8Item(u8* data, SCItemID id) {
    return FindIntegerItem(data, id, TYPE_BYTE);
}

BOOL SCFindS8Item(s8* data, SCItemID id) {
    return FindIntegerItem(data, id, TYPE_BYTE);
}

BOOL SCFindU32Item(u32* data, SCItemID id) {
    return FindIntegerItem(data, id, TYPE_LONG);
}

BOOL SCReplaceU8Item(u8 data, SCItemID id) {
    return ReplaceIntegerItem(&data, id, TYPE_BYTE);
}

static void __SCFlushSyncCallback(u32 result) {
    OSWakeupThread(&Control.threadQueue);
}

void SCFlushAsync(SCFlushCallback callback) {
    SCControl* control = &Control;
    BOOL enabled;
    u32 status;

    enabled = OSDisableInterrupts();
    status = BgJobStatus;
    if (status == SC_STATUS_OK) {
        SetBgJobStatus(SC_STATUS_BUSY);
        if (callback == NULL) {
            callback = __SCFlushSyncCallback;
        }
        control->flushCallback = callback;
        control->flushResult = SC_STATUS_OK;
        control->needClose = FALSE;
        control->flushSize = GetConfBufSize();
        if (IsDirty() == FALSE) {
            OSRestoreInterrupts(enabled);
            FinishFromFlush();
            return;
        }
        ClearDirtyFlag();
        memcpy(ConfBufForFlush, GetConfBuf(), sizeof(ConfBufForFlush));
        OSRestoreInterrupts(enabled);

        control->step = STEP_GET_FILE_TYPE;
        if (NANDPrivateGetTypeAsync(ConfFileName, &control->nand.type, MyNandCallback, &control->commandBlock) !=
            NAND_RESULT_OK) {
            ErrorFromFlush();
            return;
        }
    } else {
        if (callback) {
            callback((status == SC_STATUS_BUSY) ? status : SC_STATUS_ERROR);
        }
        OSRestoreInterrupts(enabled);
    }
}

// Each case checks the finished step and starts the next one
static void MyNandCallback(s32 result, NANDCommandBlock* block) {
    SCControl* control = &Control;

    switch (control->step) {
        case STEP_GET_FILE_TYPE:
            if (result == NAND_RESULT_OK && control->nand.type == NAND_TYPE_FILE) {
                control->step = STEP_GET_FILE_STATUS;
                if (NANDPrivateGetStatusAsync(ConfFileName, &control->nand.status, MyNandCallback,
                                              &control->commandBlock) != NAND_RESULT_OK) {
                    goto error;
                }
                break;
            } else {
                goto deleteFile;
            }

        case STEP_GET_FILE_STATUS:
            if (result == NAND_RESULT_OK && control->nand.status.permission == NAND_PERM_ALL) {
                goto openFile;
            }
        deleteFile:
            control->step = STEP_DELETE_FILE;
            if (NANDPrivateDeleteAsync(ConfFileName, MyNandCallback, &control->commandBlock) != NAND_RESULT_OK) {
                goto error;
            }
            break;

        case STEP_DELETE_FILE:
            control->step = STEP_GET_DIR_TYPE;
            if (NANDPrivateGetTypeAsync(ConfDirName, &control->nand.type, MyNandCallback, &control->commandBlock) !=
                NAND_RESULT_OK) {
                goto error;
            }
            break;

        case STEP_GET_DIR_TYPE:
            if (result == NAND_RESULT_OK && control->nand.type == NAND_TYPE_DIR) {
                goto createFile;
            } else {
                control->step = STEP_CREATE_DIR;
                if (NANDPrivateCreateDirAsync(ConfDirName, NAND_PERM_ALL, 0, MyNandCallback, &control->commandBlock) !=
                    NAND_RESULT_OK) {
                    goto error;
                }
                break;
            }

        case STEP_CREATE_DIR:
        createFile:
            control->step = STEP_CREATE_FILE;
            if (NANDPrivateCreateAsync(ConfFileName, NAND_PERM_ALL, 0, MyNandCallback, &control->commandBlock) !=
                NAND_RESULT_OK) {
                goto error;
            }
            break;

        case STEP_CREATE_FILE:
        openFile:
            control->step = STEP_OPEN_FILE;
            if (NANDPrivateOpenAsync(ConfFileName, &control->fileInfo, NAND_ACCESS_WRITE, MyNandCallback,
                                     &control->commandBlock) != NAND_RESULT_OK) {
                goto error;
            }
            break;

        case STEP_OPEN_FILE:
            if (result != NAND_RESULT_OK) {
                goto error;
            }
            control->needClose = TRUE;
            control->step = STEP_WRITE_FILE;
            if (NANDWriteAsync(&control->fileInfo, ConfBufForFlush, control->flushSize, MyNandCallback,
                               &control->commandBlock) != NAND_RESULT_OK) {
                goto error;
            }
            break;

        case STEP_WRITE_FILE:
            if (result == control->flushSize) {
                control->needClose = FALSE;
                control->step = STEP_CLOSE_FILE;
                if (NANDCloseAsync(&control->fileInfo, MyNandCallback, &control->commandBlock) != NAND_RESULT_OK) {
                    goto error;
                }
                break;
            } else {
                goto error;
            }

        case STEP_CLOSE_FILE:
            if (result != NAND_RESULT_OK) {
                goto error;
            }
        case STEP_CLOSE_FILE_AFTER_ERROR:
            FinishFromFlush();
            break;

        default:
            break;
    }
    return;

error:
    ErrorFromFlush();
}

static void FinishFromFlush(void) {
    SCControl* control = &Control;
    SCFlushCallback callback;

    if (control->flushResult != SC_STATUS_OK) {
        SetDirtyFlag();
    }

    callback = control->flushCallback;
    if (callback) {
        control->flushCallback = NULL;
        callback(control->flushResult);
        if (control->threadQueue.head != NULL) {
            OSWakeupThread(&control->threadQueue);
        }
    }
    SetBgJobStatus(control->flushResult);
}

static void ErrorFromFlush(void) {
    SCControl* control = &Control;

    control->flushResult = SC_STATUS_ERROR;
    if (control->needClose) {
        control->step = STEP_CLOSE_FILE_AFTER_ERROR;
        if (NANDCloseAsync(&control->fileInfo, MyNandCallback, &control->commandBlock) == NAND_RESULT_OK) {
            return;
        }
    }
    FinishFromFlush();
}

static BOOL IsDirty(void) {
    return DirtyFlag ? TRUE : FALSE;
}
