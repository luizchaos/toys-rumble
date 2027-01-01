#include "revolution/bte_sdp.h"

#include <string.h>

// Registers the information of the device
u8 WBT_ExtCreateRecord(void) {
    SdpLocalDeviceInfo local;
    u32 handle = 0;
    SdpDeviceInfo* info;
    u8 version[2];
    u16 group = SDP_CLASS_PUBLIC_GROUP;

    if (SDP_GetLocalDiRecord(&local, &handle) != SDP_OK) {
        info = &local.info;
        memset(info, 0, sizeof(*info));
        info->vendor = 15;
        info->vendorSource = 1;
        info->isPrimary = TRUE;
        if (SDP_SetLocalDiRecord(info, &handle) != SDP_OK) {
            handle = 0;
            return FALSE;
        }
    }

    SDP_AddUuidSequence(handle, SDP_ATTRIBUTE_BROWSE_GROUPS, 1, &group);
    version[0] = 0;
    version[1] = 1;
    SDP_AddAttribute(handle, SDP_ATTRIBUTE_STACK_VERSION, SDP_UINT, sizeof(version), version);
    return TRUE;
}
