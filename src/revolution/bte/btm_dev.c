#include "revolution/bte_manager_private.h"

#include <string.h>

// The devices that the security knows

static BtmDevice* FindOldest(void);

u8 BTM_SecAddDevice(BD_ADDR address, DEV_CLASS deviceClass, BD_NAME name, u8* features, u32* trusted, LINK_KEY key) {
    BtmDevice* device;

    if ((device = btm_find_dev(address)) == NULL) {
        if ((device = btm_sec_alloc_dev(address)) == NULL) {
            return FALSE;
        }
    } else {
        device->time = gBtm.deviceCount++;
    }
    if (deviceClass) {
        memcpy(device->deviceClass, deviceClass, DEV_CLASS_LEN);
    }
    memset(device->name, 0, sizeof(device->name));
    if (name && name[0] != 0) {
        device->flags |= BTM_DEVICE_HAS_NAME;
        strncpy((char*)device->name, (char*)name, BTM_NAME_SIZE - 1);
    }
    if (features) {
        memcpy(device->features, features, sizeof(device->features));
    } else {
        memset(device->features, 0, sizeof(device->features));
    }
    BTM_COPY_TRUST(device->trusted, trusted);
    if (key) {
        device->flags |= BTM_DEVICE_HAS_KEY;
        memcpy(device->key, key, sizeof(LINK_KEY));
    }
    return TRUE;
}

u8 BTM_SecDeleteDevice(BD_ADDR address) {
    BtmDevice* device;

    if ((device = btm_find_dev(address)) == NULL) {
        return FALSE;
    }
    btm_sec_free_dev(device);
    BTM_DeleteStoredLinkKey(address, NULL);
    return TRUE;
}

char* BTM_SecReadDevName(BD_ADDR address) {
    char* name = NULL;
    BtmDevice* device;

    if ((device = btm_find_dev(address)) != NULL) {
        name = (char*)device->name;
    }
    return name;
}

// Without a free one, takes the place of the oldest
BtmDevice* btm_sec_alloc_dev(BD_ADDR address) {
    BtmDevice* device = NULL;
    BtmInquiryInfo* info;
    int i;

    for (i = 0; i < BTM_DEVICES; i++) {
        if (!(gBtm.devices[i].flags & BTM_DEVICE_IN_USE)) {
            device = &gBtm.devices[i];
            break;
        }
    }
    if (!device) {
        device = FindOldest();
    }
    memset(device, 0, sizeof(BtmDevice));
    device->flags = BTM_DEVICE_IN_USE;
    device->isConnected = FALSE;
    if ((info = BTM_InqDbRead(address)) != NULL) {
        memcpy(device->deviceClass, info->result.deviceClass, DEV_CLASS_LEN);
    } else {
        memcpy(device->deviceClass, gBtm.connectClass, DEV_CLASS_LEN);
    }
    memcpy(device->address, address, BD_ADDR_LEN);
    device->handle = BTM_GetHCIConnHandle(address);
    device->time = gBtm.deviceCount++;
    return device;
}

void btm_sec_free_dev(BtmDevice* device) {
    device->flags = 0;
}

BtmDevice* btm_find_dev_by_handle(u16 handle) {
    BtmDevice* device = gBtm.devices;
    int i;

    for (i = 0; i < BTM_DEVICES; i++, device++) {
        if (device->flags & BTM_DEVICE_IN_USE && device->handle == handle) {
            return device;
        }
    }
    return NULL;
}

BtmDevice* btm_find_dev(BD_ADDR address) {
    BtmDevice* device = gBtm.devices;
    int i;

    for (i = 0; i < BTM_DEVICES; i++, device++) {
        if (device->flags & BTM_DEVICE_IN_USE && memcmp(device->address, address, BD_ADDR_LEN) == 0) {
            return device;
        }
    }
    return NULL;
}

// The ones without a key go first
static BtmDevice* FindOldest(void) {
    BtmDevice* device = gBtm.devices;
    BtmDevice* oldest = device;
    u32 time = 0xFFFFFFFF;
    int i;

    for (i = 0; i < BTM_DEVICES; i++, device++) {
        if (device->flags & BTM_DEVICE_IN_USE && !(device->flags & BTM_DEVICE_HAS_KEY)) {
            if (device->time < time) {
                oldest = device;
                time = device->time;
            }
        }
    }
    if (time != 0xFFFFFFFF) {
        return oldest;
    }
    device = gBtm.devices;
    for (i = 0; i < BTM_DEVICES; i++, device++) {
        if (device->flags & BTM_DEVICE_IN_USE) {
            if (device->time < time) {
                oldest = device;
                time = device->time;
            }
        }
    }
    return oldest;
}
