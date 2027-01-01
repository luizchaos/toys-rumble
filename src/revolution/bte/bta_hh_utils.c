#include "revolution/bte_app.h"

#include <string.h>

// The keys of a keyboard, as the HID standard says them
#define KEY_A 4
#define KEY_Z 0x1D
#define KEY_1 0x1E
#define KEY_9 0x26
#define KEY_0 0x27
#define KEY_SLASH 0x38
#define KEY_CAPS_LOCK 0x39
#define KEY_F1 0x3A
#define KEY_F12 0x45
#define KEY_INSERT 0x49
#define KEY_PAD_POINT 0x63
#define KEY_PAD_4 0x5C

#define KEYS_CONTROL 0x11
#define KEYS_SHIFT 0x22
#define KEYS_ALT 0x44

#define VIRTUAL_NUM_LOCK 0xFF
#define VIRTUAL_COMMA 0xBC

// From KEY_0
static const u8 sSymbols[] = {
    0x30, 0x0D, 0x1B, 8, 9, 0x20, 0xBD, 0xBB, 0xDB, 0xDD, 0xDC, 0xDC, 0xBA, 0xDE, 0xC0, 0xBC, 0xBE, 0xBF,
};

// From KEY_INSERT
static const u8 sPad[] = {
    0x2D, 0x24, 0x21, 0x2E, 0x23, 0x22, 0x27, 0x25, 0x28, 0x26, 0xFF, 0xBF, 0x6A, 0x6D,
    0x6B, 0x0D, 0x23, 0x28, 0x22, 0x25, 0,    0x27, 0x24, 0x26, 0x21, 0x2D, 0x2E,
};

// The one of an address, or a free one, that gets the address
u8 bta_hh_find_cb(BD_ADDR address) {
    u8 i;

    for (i = 0; i < HH_DEVICES; i++) {
        if (bdcmp(address, gHh.devices[i].address) == 0 && bdcmp(address, bd_addr_null) != 0) {
            BTA_LOG(DEBUG, LogMsg_2(BTA_TRACE | BT_TRACE_DEBUG, "found kdev_cb[%d] hid_handle = %d ",
                i, gHh.devices[i].handle));
            return i;
        } else {
            BTA_LOG(DEBUG, LogMsg_4(BTA_TRACE | BT_TRACE_DEBUG, "in_use ? [%d] kdev[%d].hid_handle = %d state = [%d]",
                gHh.devices[i].isUsed, i, gHh.devices[i].handle, gHh.devices[i].state));
        }
    }
    for (i = 0; i < HH_DEVICES; i++) {
        if (!gHh.devices[i].isUsed) {
            bdcpy(gHh.devices[i].address, address);
            break;
        }
    }
    BTA_LOG(DEBUG, LogMsg_2(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_find_cb:: index = %d while max = %d", i, HH_DEVICES));
    return i;
}

void bta_hh_clean_up_kdev(HhDevice* device) {
    u8 index;

    if (device->handle != HH_NO_HANDLE) {
        gHh.indices[device->handle] = HH_NO_DEVICE;
    }
    index = device->index;
    utl_freebuf((void**)&device->descriptor.data);
    memset(device, 0, sizeof(*device));
    device->index = index;
    device->state = HH_STATE_IDLE;
    device->handle = HH_NO_HANDLE;
}

void bta_hh_add_device_to_list(HhDevice* device, u8 handle, u16 attributes, HidDescriptor* descriptor, u8 subclass,
                               u8 app) {
    BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "subclass = 0x%2x", subclass));
    device->handle = handle;
    device->isUsed = TRUE;
    device->attributes = attributes;
    device->subclass = subclass;
    device->app = app;
    if (descriptor) {
        utl_freebuf((void**)&device->descriptor.data);
        if (descriptor->size && (device->descriptor.data = GKI_getbuf(descriptor->size)) != NULL) {
            device->descriptor.size = descriptor->size;
            memcpy(device->descriptor.data, descriptor->data, descriptor->size);
        }
    }
}

// Is it a type of device that we use?
u8 bta_hh_tod_spt(HhDevice* device, u8 subclass) {
    u8 i;
    u8 kind = subclass >> 2;

    for (i = 0; i < gHhConfig->kindCount; i++) {
        if (kind == (u8)gHhConfig->kinds[i].kind) {
            device->app = gHhConfig->kinds[i].app;
            return TRUE;
        }
    }
    return FALSE;
}

void bta_hh_parse_keybd_rpt(HhInput* input, u8* report, u16 size) {
    HhKeyboard* keyboard = &gHh.keyboard;
    u8 modifiers;
    u8 key;
    u16 i;
    u16 j;
    u8 keys[HH_REPORT_SIZE];

    BTA_LOG(DEBUG, LogMsg_2(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_parse_keybd_rpt:  (report=%p, report_len=%d) called",
        (u32)report, size));
    if (size < 2) {
        return;
    }
    modifiers = *report++;
    size--;
    if (size > HH_REPORT_SIZE) {
        size = HH_REPORT_SIZE;
    }
    memset(keys, 0, HH_REPORT_SIZE);
    memcpy(keys, report, size);
    keyboard->isShift = (modifiers & KEYS_SHIFT) != 0;
    keyboard->isControl = (modifiers & KEYS_CONTROL) != 0;
    if (modifiers & KEYS_ALT) {
        BTA_LOG(ERROR, LogMsg_0(BTA_TRACE | BT_TRACE_ERROR, "Alt key pressed"));
        keyboard->isAlt = TRUE;
    } else if (keyboard->isAlt) {
        BTA_LOG(ERROR, LogMsg_0(BTA_TRACE | BT_TRACE_ERROR, "Alt key not pressed"));
        keyboard->isAlt = FALSE;
    }
    input->data.keyboard.isShift = keyboard->isShift;
    input->data.keyboard.isControl = keyboard->isControl;
    input->data.keyboard.isAlt = keyboard->isAlt;

    // Only the new keys
    for (i = 0; i < size; i++) {
        for (j = 0; j < HH_REPORT_SIZE; j++) {
            if (keys[i] == keyboard->last[j]) {
                keys[i] = 0;
            }
        }
    }
    for (i = 0; i < size; i++) {
        BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "this_char = %02x", keys[i]));
        key = keys[i];
        if (key == 0) {
            continue;
        }
        if (key == KEY_CAPS_LOCK) {
            keyboard->isCapsLock = !keyboard->isCapsLock;
            continue;
        }
        if (key >= KEY_A && key <= KEY_Z) {
            key += 'A' - KEY_A;
        } else if (key >= KEY_1 && key <= KEY_9) {
            key += '1' - KEY_1;
        } else if (key >= KEY_F1 && key <= KEY_F12) {
            key += 0x70 - KEY_F1;
        } else if (key >= KEY_0 && key <= KEY_SLASH) {
            key = sSymbols[key - KEY_0];
        } else if (key == KEY_PAD_4) {
            key = VIRTUAL_COMMA;
        } else if (key >= KEY_INSERT && key <= KEY_PAD_POINT) {
            key = sPad[key - KEY_INSERT];
            if (key == VIRTUAL_NUM_LOCK) {
                keyboard->isNumLock = !keyboard->isNumLock;
                continue;
            }
        } else {
            BTA_LOG(ERROR, LogMsg_1(BTA_TRACE | BT_TRACE_ERROR,
                "BTA_HhParseKeybdRpt:  Cannot interpret scan code                 0x%02x", key));
            continue;
        }
        input->data.keyboard.isCapsLock = keyboard->isCapsLock;
        input->data.keyboard.key = key;
    }
    memset(keyboard->last, 0, HH_REPORT_SIZE);
    memcpy(keyboard->last, report, size);
}

void bta_hh_parse_mice_rpt(HhInput* input, u8* report, u16 size) {
    u8 i;

    BTA_LOG(DEBUG, LogMsg_2(BTA_TRACE | BT_TRACE_DEBUG,
        "bta_hh_parse_mice_rpt:  bta_keybd_rpt_rcvd(report=%p,                 report_len=%d) called", (u32)report,
            size));
    if (size < 3) {
        return;
    }
    if (size > HH_REPORT_SIZE) {
        size = HH_REPORT_SIZE;
    }
    for (i = 0; i < size; i++) {
        BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "this_char = %02x", report[i]));
    }
    input->data.mouse.buttons = report[0] & 7;
    input->data.mouse.x = report[1];
    input->data.mouse.y = report[2];
    BTA_LOG(DEBUG, LogMsg_1(BTA_TRACE | BT_TRACE_DEBUG, "mice button: 0x%2x", input->data.mouse.buttons));
    BTA_LOG(DEBUG, LogMsg_2(BTA_TRACE | BT_TRACE_DEBUG, "mice move: x = %d y = %d",
        input->data.mouse.x, input->data.mouse.y));
}

void bta_hh_trace_dev_db(void) {
    u8 i;

    BTA_LOG(DEBUG, LogMsg_0(BTA_TRACE | BT_TRACE_DEBUG, "bta_hh_trace_dev_db:: Device DB list********************"));
    for (i = 0; i < HH_DEVICES; i++) {
        BTA_LOG(DEBUG, LogMsg_3(BTA_TRACE | BT_TRACE_DEBUG, "kdev[%d] in_use[%d]  handle[%d] ",
            i, gHh.devices[i].isUsed, gHh.devices[i].handle));
        BTA_LOG(DEBUG, LogMsg_4(BTA_TRACE | BT_TRACE_DEBUG,
            "\t\t\t attr_mask[%04x] state [%d] sub_class[%02x] index = %d", gHh.devices[i].attributes,
                gHh.devices[i].state, gHh.devices[i].subclass, gHh.devices[i].index));
    }
    BTA_LOG(DEBUG, LogMsg_0(BTA_TRACE | BT_TRACE_DEBUG, "*********************************************************"));
}
