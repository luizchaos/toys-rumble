#ifndef REVOLUTION_USB_H
#define REVOLUTION_USB_H

#include "revolution/ios.h"

#ifdef __cplusplus
extern "C" {
#endif

#define USB_MAX_ISO_PACKETS 8
#define USB_MAX_ISO_PACKET_SIZE 1023

typedef struct USBDeviceDescriptor {
    u8 length;
    u8 descriptorType;
    u16 usbVersion;
    u8 deviceClass;
    u8 deviceSubClass;
    u8 deviceProtocol;
    u8 maxPacketSize;
    u16 vendorId;
    u16 productId;
    u16 deviceVersion;
    u8 manufacturerIndex;
    u8 productIndex;
    u8 serialNumberIndex;
    u8 configurationCount;
} USBDeviceDescriptor;

typedef struct USBDeviceInfo {
    IOSFd fd;
    u16 vendorId;
    u16 productId;
} USBDeviceInfo;

typedef struct USBIsoTransfer {
    void* data;
    u8 packetCount;
    u16* packetSizes;
} USBIsoTransfer;

typedef void (*USBCallback)(IOSError result, void* arg);
typedef void (*USBIsoCallback)(IOSError result, USBIsoTransfer* transfer, void* arg);

IOSError IUSB_OpenLib(void);
IOSError IUSB_CloseLib(void);

IOSError IUSB_OpenDeviceIds(const char* host, u16 vendorId, u16 productId, IOSFd* fd);
IOSError IUSB_OpenDeviceIdsAsync(const char* host, u16 vendorId, u16 productId, USBCallback callback, void* arg);
IOSError IUSB_CloseDevice(IOSFd fd);
IOSError IUSB_CloseDeviceAsync(IOSFd fd, USBCallback callback, void* arg);
IOSError IUSB_GetDeviceList(const char* path, USBDeviceInfo* list, u8 maxDevices, u8 deviceClass, u8* deviceCount);

IOSError IUSB_ReadIntrMsg(IOSFd fd, u32 endpoint, u32 length, void* data);
IOSError IUSB_ReadIntrMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg);
IOSError IUSB_WriteIntrMsg(IOSFd fd, u32 endpoint, u32 length, void* data);
IOSError IUSB_WriteIntrMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg);

IOSError IUSB_ReadBlkMsg(IOSFd fd, u32 endpoint, u32 length, void* data);
IOSError IUSB_ReadBlkMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg);
IOSError IUSB_WriteBlkMsgAsync(IOSFd fd, u32 endpoint, u32 length, void* data, USBCallback callback, void* arg);

IOSError IUSB_ReadCtrlMsg(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data);
IOSError IUSB_ReadCtrlMsgAsync(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data,
                               USBCallback callback, void* arg);
IOSError IUSB_WriteCtrlMsg(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data);
IOSError IUSB_WriteCtrlMsgAsync(IOSFd fd, u8 requestType, u8 request, u16 value, u16 index, u16 length, void* data,
                                USBCallback callback, void* arg);

IOSError IUSB_IsoMsgAsync(IOSFd fd, u8 endpoint, USBIsoTransfer* transfer, USBIsoCallback callback, void* arg);

IOSError IUSB_GetAsciiStr(IOSFd fd, u8 endpoint, u16 index, u16 language, char* text, u16 length);
IOSError IUSB_GetAsciiStrAsync(IOSFd fd, u8 endpoint, u16 index, u16 language, char* text, u16 length,
                               USBCallback callback, void* arg);
IOSError IUSB_GetDevDescr(IOSFd fd, USBDeviceDescriptor* descriptor);
IOSError IUSB_GetDevDescrAsync(IOSFd fd, USBDeviceDescriptor* descriptor, USBCallback callback, void* arg);

IOSError IUSB_SuspendDevice(IOSFd fd);
IOSError IUSB_ResumeDevice(IOSFd fd);
IOSError IUSB_ResetDevice(IOSFd fd);

IOSError IUSB_GetRhDesca(IOSFd fd, u32* descriptor);
IOSError IUSB_GetRhPortStatus(IOSFd fd, u8 port, u32* status);
IOSError IUSB_SetRhPortStatus(IOSFd fd, u8 port, u32 status);

IOSError IUSB_DeviceRemovalNotifyAsync(IOSFd fd, IOSIpcCallback callback, void* arg);
IOSError IUSB_DeviceInsertionNotifyAsync(const char* path, u16 vendorId, u16 productId, USBCallback callback,
                                         void* arg);
IOSError IUSB_DeviceClassInsertionNotifyAsync(const char* path, u8 deviceClass, USBCallback callback, void* arg);
IOSError IUSB_RegisterInsertionNotifyWithIdAsync(const char* path, u16 vendorId, u16 productId, USBCallback callback,
                                                 void* arg);

#ifdef __cplusplus
}
#endif

#endif
