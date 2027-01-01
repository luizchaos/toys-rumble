#ifndef REVOLUTION_BTE_MANAGER_H
#define REVOLUTION_BTE_MANAGER_H

#include "revolution/bte_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

// The manager of the devices and of the security (BTM)

// Errors of the controller
#define HCI_OK 0
#define HCI_ERROR_PAGE_TIMEOUT 4
#define HCI_ERROR_AUTHENTICATION 5
#define HCI_ERROR_NO_KEY 6
#define HCI_ERROR_TOO_MANY_LINKS 9
#define HCI_ERROR_REJECTED_SECURITY 0xE
#define HCI_ERROR_REJECTED_DEVICE 0xF
#define HCI_ERROR_USER_ENDED 0x13
#define HCI_ERROR_LOW_RESOURCES 0x14
#define HCI_ERROR_POWER_OFF 0x15
#define HCI_ERROR_REPEATED_ATTEMPTS 0x17
#define HCI_ERROR_NO_PAIRING 0x18
#define HCI_ERROR_UNKNOWN 0x1F
#define HCI_ERROR_ENCRYPTION_MODE 0x25
#define HCI_ERROR_UNIT_KEY_USED 0x26
#define HCI_ERROR_NO_UNIT_KEY 0x29

enum {
    BTM_OK,
    BTM_STARTED,
    BTM_IS_BUSY,
    BTM_NO_MEMORY,
    BTM_NOT_SUPPORTED,
    BTM_BAD_VALUE,
    BTM_BAD_MODE,
    BTM_BAD_ADDRESS,
    BTM_TIMEOUT,
    BTM_BAD_RETURN,
    BTM_FAILED,
    BTM_NO_PERMISSION,
    BTM_WAS_RESET,
    BTM_STORED,
};

#define BTM_NAME_SIZE 65

typedef u8 BtmName[BTM_NAME_SIZE];
typedef void (*BtmCallback)(void* result);
typedef void (*BtmSecurityCallback)(BD_ADDR address, void* data, u8 result);

// Who asks for a security check over a service
#define BTM_PROTOCOL_SERIAL 3
#define BTM_PROTOCOL_HID 6

#define BTM_SERVICE_HID_SECURE 32
#define BTM_SERVICE_HID_OPEN 33
#define BTM_SERVICE_HID_INTERRUPT 34

#define BTM_POWER_ONLY_ID 0x80 // The same mode for everyone

typedef tBTM_PM_PWR_MD BtmPowerMode;

typedef struct BtmInquiryResult {
    u16 clockOffset;
    BD_ADDR address;
    DEV_CLASS deviceClass;
    u8 repetitionMode;
    u8 periodMode;
    u8 scanMode;
    s8 rssi;
} BtmInquiryResult;

typedef struct BtmInquiryInfo {
    BtmInquiryResult result;
    u8 isNameKnown;
} BtmInquiryInfo;

typedef struct BtmInquiryEnd {
    u8 status;
    u8 count;
} BtmInquiryEnd;

typedef struct BtmRemoteName {
    u16 status;
    u16 size;
    BD_NAME name;
} BtmRemoteName;

typedef struct BtmSignal {
    u8 status;
    u8 error;
    s8 strength;
    BD_ADDR address;
} BtmSignal;

typedef struct BtmQuality {
    u8 status;
    u8 error;
    u8 quality;
    BD_ADDR address;
} BtmQuality;

void btm_init(void);
void btm_discovery_db_init(void);
u16 btm_get_acl_disc_reason_code(void);
void btm_sec_mx_access_request(BD_ADDR address, u16 service, u8 isOut, u32 protocol, u32 channel,
                               BtmSecurityCallback callback, void* data);

u8 BTM_SetSecurityLevel(u8 isOut, char* name, u8 id, u8 level, u16 service, u32 protocol, u32 channel);
u8 BTM_ReadRemoteDeviceName(BD_ADDR address, BtmCallback callback);
u8 BTM_SecAddDevice(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, u8* features, u32* trusted, LINK_KEY key);
u8 BTM_SecDeleteDevice(BD_ADDR address);
char* BTM_SecReadDevName(BD_ADDR address);
u16 BTM_GetHCIConnHandle(BD_ADDR address);
u16 BTM_IsInquiryActive(void);
u8 BTM_SetDiscoverability(u16 mode, u16 window, u16 period);
u8 BTM_SetConnectability(u16 mode, u16 window, u16 period);
u8 BTM_CancelInquiry(void);
u8 BTM_CancelRemoteDeviceName(void);
u8 BTM_ClearInqDb(BD_ADDR address);
u8 BTM_SetLinkPolicy(BD_ADDR address, u16* policy);
u8 BTM_SetLinkSuperTout(BD_ADDR address, u16 timeout);
u8 BTM_IsAclConnectionUp(BD_ADDR address);
u16 BTM_GetNumAclLinks(void);
u8 BTM_ReadLinkPolicy(BD_ADDR address, BtmCallback callback);
u8 BTM_ReadRSSI(BD_ADDR address, BtmCallback callback);
u8 BTM_ReadLinkQuality(BD_ADDR address, BtmCallback callback);
void BTM_SendHciReset(BtmCallback callback);
u8 BTM_SetLocalDeviceName(char* name);
u8 BTM_ReadLocalDeviceAddr(BtmCallback callback);
u8 BTM_WriteVoiceSettings(u16 settings);
u8 BTM_EnableTestMode(void);
u8* BTM_ReadDeviceClass(void);
void BTM_SetPinType(u8 type, u8* pin, u8 size);
u8 BTM_SetInquiryMode(u8 mode);
u8 BTM_SetPageScanType(u16 type);
u8 BTM_SetInquiryScanType(u16 type);
BtmInquiryInfo* BTM_InqDbFirst(void);
BtmInquiryInfo* BTM_InqDbNext(BtmInquiryInfo* info);

#ifdef __cplusplus
}
#endif

#endif
