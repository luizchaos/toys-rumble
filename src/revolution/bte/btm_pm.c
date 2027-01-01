#include "revolution/bte_manager_private.h"

#include <string.h>

// The power modes of the links

#define MODES 3
#define MODE_ALREADY_KNOWN 0x80

enum {
    USE_FIRST = 1,
    USE_SECOND,
    USE_BOTH,
};

static int FindLink(BD_ADDR address);
static BtmPowerMode* Compare(BtmPowerMode* first, BtmPowerMode* second, BtmPowerMode* result);
static u8 Choose(u8 user, BtmPowerLink* power, BtmPowerMode* mode, BtmPowerMode* result);
static u8 Ask(u8 user, int link, BtmPowerMode* mode);

// Where the features of the controller have each mode
const u8 gBtmModeByte[MODES] = {0, 0, 1};
const u8 gBtmModeBit[MODES] = {0x40, 0x80, 0x01};

const u8 gBtmModeChoice[MODES * MODES] = {
    USE_BOTH,  USE_SECOND, USE_SECOND, // Hold
    USE_FIRST, USE_BOTH,   USE_FIRST,  // Sniff
    USE_FIRST, USE_SECOND, USE_BOTH,   // Park
};

u8 BTM_PmRegister(u8 mask, u8* user, tBTM_PM_STATUS_CBACK* callback) {
    int i;

    if (mask & BTM_POWER_USER_LEAVES) {
        if (*user >= BTM_POWER_USERS) {
            return BTM_BAD_VALUE;
        } else {
            gBtm.powerUsers[*user].mask = 0;
            return BTM_OK;
        }
    }
    for (i = 0; i < BTM_POWER_USERS; i++) {
        if (gBtm.powerUsers[i].mask == 0) {
            if (mask & BTM_POWER_USER_LISTENS) {
                if (!callback) {
                    return BTM_BAD_VALUE;
                }
                gBtm.powerUsers[i].callback = callback;
            }
            gBtm.powerUsers[i].mask = mask;
            *user = i;
            return BTM_OK;
        }
    }
    return BTM_NO_MEMORY;
}

u8 BTM_SetPowerMode(u8 user, BD_ADDR address, BtmPowerMode* wanted) {
    u8* features;
    int index;
    int link;
    BtmPowerLink* power = NULL;
    u8 mode;

    if (user >= BTM_POWER_USERS) {
        user = BTM_POWER_ONLY_ID;
    }
    if (!wanted) {
        return BTM_BAD_VALUE;
    }
    mode = wanted->mode & ~BTM_POWER_FORCE;
    link = FindLink(address);
    if (link == BTM_LINKS) {
        return BTM_BAD_ADDRESS;
    }
    power = &gBtm.power[link];
    if (mode != BTM_POWER_ACTIVE) {
        index = mode - BTM_POWER_HOLD;
        features = BTM_ReadLocalFeatures();
        if (!(features[gBtmModeByte[index]] & gBtmModeBit[index])) {
            return BTM_NOT_SUPPORTED;
        }
    }
    if (mode == power->state) {
        if (mode == BTM_POWER_ACTIVE || (wanted->max >= power->interval && wanted->min <= power->interval)) {
            return BTM_OK;
        }
    }
    if (user != BTM_POWER_ONLY_ID && gBtm.powerUsers[user].mask & BTM_POWER_USER_SETS) {
        power->wanted[user] = *wanted;
        power->hasChanged = TRUE;
    }
    if (power->state == BTM_POWER_HOLD || power->state == BTM_POWER_PENDING || gBtm.powerLink != BTM_LINKS) {
        return BTM_STORED;
    }
    return Ask(user, link, wanted);
}

u8 BTM_ReadPowerMode(BD_ADDR address, u8* mode) {
    int link;

    if ((link = FindLink(address)) == BTM_LINKS) {
        return BTM_BAD_ADDRESS;
    }
    *mode = gBtm.power[link].state;
    return BTM_OK;
}

void btm_pm_reset(void) {
    int i;
    tBTM_PM_STATUS_CBACK* callback = NULL;

    if (gBtm.powerUser != BTM_POWER_ONLY_ID && gBtm.powerUsers[gBtm.powerUser].mask & BTM_POWER_USER_LISTENS) {
        callback = gBtm.powerUsers[gBtm.powerUser].callback;
    }
    gBtm.powerLink = BTM_LINKS;
    for (i = 0; i < BTM_POWER_USERS; i++) {
        gBtm.powerUsers[i].mask = 0;
    }
    if (callback) {
        callback(gBtm.links[gBtm.powerLink].address, BTM_POWER_ERROR, BTM_WAS_RESET, HCI_OK);
    }
}

void btm_pm_sm_alloc(u8 link) {
    BtmPowerLink* power = &gBtm.power[link];

    memset(power, 0, sizeof(*power));
    power->state = BTM_POWER_ACTIVE;
}

static int FindLink(BD_ADDR address) {
    BtmLink* link = gBtm.links;
    u8 i;

    for (i = 0; i < BTM_LINKS; i++, link++) {
        if (link->isUsed && memcmp(link->address, address, BD_ADDR_LEN) == 0) {
            break;
        }
    }
    return i;
}

// The mode that is good for the two, or NULL if only the active one is
static BtmPowerMode* Compare(BtmPowerMode* first, BtmPowerMode* second, BtmPowerMode* result) {
    u8 choice;

    if (!first) {
        *result = *second;
        return second;
    }
    if (second->mode == BTM_POWER_ACTIVE || first->mode == BTM_POWER_ACTIVE) {
        return NULL;
    }
    if (first->mode & BTM_POWER_FORCE) {
        *result = *first;
        result->mode &= ~BTM_POWER_FORCE;
        return result;
    }
    if (second->mode & BTM_POWER_FORCE) {
        *result = *second;
        result->mode &= ~BTM_POWER_FORCE;
        return result;
    }
    choice = (first->mode - BTM_POWER_HOLD) * MODES + (second->mode - BTM_POWER_HOLD);
    choice = gBtmModeChoice[choice];
    switch (choice) {
        case USE_FIRST:
            *result = *first;
            return first;
        case USE_SECOND:
            *result = *second;
            return second;
        case USE_BOTH:
            result->mode = first->mode;
            result->max = first->max < second->max ? first->max : second->max;
            result->min = first->min > second->min ? first->min : second->min;
            if (result->max < result->min) {
                return NULL;
            }
            if (result->mode == BTM_POWER_SNIFF) {
                result->attempt = first->attempt > second->attempt ? first->attempt : second->attempt;
                result->timeout = first->timeout > second->timeout ? first->timeout : second->timeout;
            }
            return result;
    }
    return NULL;
}

static u8 Choose(u8 user, BtmPowerLink* power, BtmPowerMode* mode, BtmPowerMode* result) {
    int i;
    BtmPowerMode* chosen = NULL;

    if (mode && mode->mode & BTM_POWER_FORCE) {
        *result = *mode;
        result->mode &= ~BTM_POWER_FORCE;
        return result->mode;
    }
    for (i = 0; i < BTM_POWER_USERS; i++) {
        if (gBtm.powerUsers[i].mask & BTM_POWER_USER_SETS) {
            if (power->wanted[i].mode == BTM_POWER_ACTIVE) {
                return BTM_POWER_ACTIVE;
            } else {
                if (!Compare(chosen, &power->wanted[i], result)) {
                    return BTM_POWER_ACTIVE;
                }
                chosen = result;
            }
        }
    }
    if (!chosen) {
        if (mode) {
            *result = *mode;
        } else {
            return BTM_POWER_ACTIVE;
        }
    } else if (user == BTM_POWER_ONLY_ID && !Compare(mode, chosen, result)) {
        return BTM_POWER_ACTIVE;
    }
    return result->mode;
}

// From a mode that is not the active one to another, the active one comes first
static u8 Ask(u8 user, int link, BtmPowerMode* wanted) {
    BtmPowerMode result;
    u8 mode;
    void* message;
    BtmPowerLink* power = &gBtm.power[link];
    u8 hasChanged = FALSE;

    mode = Choose(user, power, wanted, &result);
    result.mode = mode;
    if (power->state == mode) {
        if (mode == BTM_POWER_ACTIVE || (result.max >= power->interval && result.min <= power->interval)) {
            return BTM_STORED;
        }
        hasChanged = TRUE;
    }
    power->hasChanged = hasChanged;
    if (mode != BTM_POWER_ACTIVE && power->state != BTM_POWER_ACTIVE) {
        power->hasChanged = TRUE;
    }
    if ((message = GKI_getpoolbuf(GKI_POOL_COMMAND)) == NULL) {
        return BTM_NO_MEMORY;
    }
    if (power->hasChanged == TRUE) {
        result.mode = BTM_POWER_ACTIVE;
    }
    gBtm.powerLink = link;
    gBtm.powerUser = user;

    switch (result.mode) {
        case BTM_POWER_ACTIVE:
            switch (power->state) {
                case BTM_POWER_SNIFF:
                    btsnd_hcic_exit_sniff_mode(message, gBtm.links[link].handle);
                    break;
                case BTM_POWER_PARK:
                    btsnd_hcic_exit_park_mode(message, gBtm.links[link].handle);
                    break;
                default:
                    gBtm.powerLink = BTM_LINKS;
                    break;
            }
            break;
        case BTM_POWER_HOLD:
            btsnd_hcic_hold_mode(message, gBtm.links[link].handle, result.max, result.min);
            break;
        case BTM_POWER_SNIFF:
            btsnd_hcic_sniff_mode(message, gBtm.links[link].handle, result.max, result.min, result.attempt,
                                  result.timeout);
            break;
        case BTM_POWER_PARK:
            btsnd_hcic_park_mode(message, gBtm.links[link].handle, result.max, result.min);
            break;
        default:
            gBtm.powerLink = BTM_LINKS;
            break;
    }
    if (gBtm.powerLink == BTM_LINKS) {
        GKI_freebuf(message);
    }
    return BTM_STARTED;
}

void btm_pm_proc_cmd_status(u8 status) {
    BtmPowerLink* power;
    u8 state;

    if (gBtm.powerLink >= BTM_LINKS) {
        return;
    }
    power = &gBtm.power[gBtm.powerLink];
    if (status == HCI_OK) {
        power->state = BTM_POWER_PENDING;
        state = BTM_POWER_PENDING;
    } else {
        state = BTM_POWER_ERROR;
    }
    if (gBtm.powerUser != BTM_POWER_ONLY_ID && gBtm.powerUsers[gBtm.powerUser].mask & BTM_POWER_USER_LISTENS) {
        gBtm.powerUsers[gBtm.powerUser].callback(gBtm.links[gBtm.powerLink].address, state, 0, status);
    }
    gBtm.powerLink = BTM_LINKS;
}

void btm_pm_proc_mode_change(u8 status, u16 handle, u8 mode, u16 interval) {
    BtmLink* link;
    BtmPowerLink* power = NULL;
    int index;
    int i;
    BtmDevice* device;

    if ((index = btm_handle_to_acl_index(handle)) >= BTM_LINKS) {
        return;
    }
    link = &gBtm.links[index];
    if (mode == BTM_POWER_ACTIVE) {
        if (link->oldPacketTypes && btm_num_sco_links_active() == 0) {
            link->oldPacketTypes = 0;
            BTM_LOG(DEBUG, LogMsg_2(BTM_TRACE | BT_TRACE_DEBUG,
                "btm mode change AFTER unsniffing; hci hdl 0x%x, types 0x%02x", handle, link->packetTypes));
            btsnd_hcic_change_conn_type(link->handle, link->packetTypes);
        }
    }
    power = &gBtm.power[index];
    power->state = mode;
    power->interval = interval;
    for (i = 0; i < BTM_POWER_USERS; i++) {
        if (mode == BTM_POWER_ACTIVE && power->wanted[i].mode == BTM_POWER_HOLD) {
            power->wanted[i].mode = BTM_POWER_ACTIVE;
        }
    }
    if (power->hasChanged == TRUE) {
        Ask(BTM_POWER_ONLY_ID, index, NULL);
    }
    for (i = 0; i < BTM_POWER_USERS; i++) {
        if (gBtm.powerUsers[i].mask & BTM_POWER_USER_LISTENS) {
            gBtm.powerUsers[i].callback(link->address, mode, interval, status);
        }
    }

    // The change of who leads waited for this
    if (gBtm.links[index].switchState == BTM_SWITCH_WAIT_MODE) {
        if (((device = btm_find_dev(gBtm.links[index].address)) != NULL) && device->flags & BTM_DEVICE_ENCRYPTED) {
            if (btsnd_hcic_set_conn_encrypt(handle, FALSE)) {
                gBtm.links[index].switchState = BTM_SWITCH_ENCRYPTION_OFF;
                return;
            }
        } else if (btsnd_hcic_switch_role(gBtm.links[index].address, !gBtm.links[index].role)) {
            gBtm.links[index].switchState = BTM_SWITCH_NONE;
            return;
        }
        gBtm.links[index].switchState = BTM_SWITCH_NONE;
        if (gBtm.controller.switchCallback) {
            gBtm.controller.switchEnd.status = status;
            gBtm.controller.switchCallback(&gBtm.controller.switchEnd.status);
            gBtm.controller.switchCallback = NULL;
        }
    }
}
