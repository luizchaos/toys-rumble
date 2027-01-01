#include "revolution/bte_app.h"

#include <string.h>

// The power of the links: the services say how each one wants them

#define MODE_ONLY_SET 1
#define MODE_NOTIFY 2
#define MODE_FORGET 4
#define MAKER_BROADCOM 15
#define VERSION_2_0 3
#define LOW_MODES (DM_POWER_PARK | DM_POWER_SNIFF)

static void OnConnection(u8 status, u8 id, u8 app, BD_ADDR address);
static void SetMode(BD_ADDR address, u8 isLate);
static u8 Park(BD_ADDR address);
static u8 Sniff(BD_ADDR address);
static void Activate(BD_ADDR address);
static void OnStatus(BD_ADDR address, u8 status, u16 value, u8 error);
static void OnTimer(BtTimer* timer);

DmServiceList gDmServices;

void bta_dm_init_pm(void) {
    memset(&gDmServices, 0, sizeof(gDmServices));
    if (gDmPower[0].app != 0) {
        bta_sys_pm_register(&OnConnection);
        BTM_PmRegister(MODE_ONLY_SET | MODE_NOTIFY, &gDm.powerId, &OnStatus);
    }
}

void bta_dm_disable_pm(void) {
    BTM_PmRegister(MODE_FORGET, &gDm.powerId, NULL);
}

static void OnConnection(u8 status, u8 id, u8 app, BD_ADDR address) {
    u8 i;
    u8 j;
    u8 k;
    u16 policy;
    u8 result;
    tBTM_VERSION_INFO version;

    // The old chips of this maker cannot sniff with voice
    result = BTM_ReadLocalVersion(&version);
    if (result == BTM_OK && version.manufacturer == MAKER_BROADCOM && version.hci_version < VERSION_2_0) {
        if (status == BTA_SCO_OPEN) {
            policy = gDmConfig.policy & (BTM_POLICY_SWITCH | BTM_POLICY_HOLD | BTM_POLICY_PARK);
            BTM_SetLinkPolicy(address, &policy);
        } else if (status == BTA_SCO_CLOSE) {
            policy = gDmConfig.policy;
            BTM_SetLinkPolicy(address, &policy);
        }
    }
    for (i = 1; i <= gDmPower[0].app; i++) {
        if (gDmPower[i].id == id && (gDmPower[i].app == DM_ANY_APP || gDmPower[i].app == app)) {
            break;
        }
    }
    if (i > gDmPower[0].app) {
        return;
    }
    for (k = 0; k < DM_POWER_TIMERS; k++) {
        if (gDm.powerTimers[k].isUsed && bdcmp(gDm.powerTimers[k].address, address) == 0) {
            bta_sys_stop_timer(&gDm.powerTimers[k].timer);
            gDm.powerTimers[k].isUsed = FALSE;
            break;
        }
    }
    if (gDmPowerSpecs[gDmPower[i].spec].actions[status][0].mode == DM_POWER_NONE) {
        return;
    }
    for (j = 0; j < gDmServices.count; j++) {
        if (gDmServices.services[j].id == id && gDmServices.services[j].app == app &&
            bdcmp(gDmServices.services[j].address, address) == 0) {
            break;
        }
    }
    if (gDmPowerSpecs[gDmPower[i].spec].actions[status][0].mode == DM_POWER_ANY) {
        if (j != gDmServices.count) {
            for (; j < gDmServices.count; j++) {
                memcpy(&gDmServices.services[j], &gDmServices.services[j + 1], sizeof(gDmServices.services[j]));
            }
            gDmServices.count--;
        }
    } else if (j == gDmServices.count) {
        if (gDmServices.count == DM_SERVICES) {
            BTA_LOG(WARNING, LogMsg_0(BTA_TRACE | BT_TRACE_WARNING, "bta_dm_act no more connected service cbs"));
            return;
        } else {
            gDmServices.services[j].id = id;
            gDmServices.services[j].app = app;
            bdcpy(gDmServices.services[j].address, address);
            gDmServices.count++;
        }
    }
    for (i = 0; i < gDm.links.count; i++) {
        if (bdcmp(gDm.links.links[i].address, address) == 0) {
            gDm.links.links[i].triedModes = 0;
            gDm.links.links[i].failedModes = 0;
            break;
        }
    }
    gDmServices.services[j].state = status;
    SetMode(address, FALSE);
}

// The mode that the most demanding service of the link wants
static void SetMode(BD_ADDR address, u8 isLate) {
    u8 action = DM_POWER_NONE;
    u16 time = 0;
    u8 i;
    u8 j;
    u8 failed = 0;
    DmLink* link = NULL;
    u8 allowed = 0;
    u8 wanted = 0;

    if (!gDm.links.count) {
        return;
    }
    for (i = 0; i < gDm.links.count; i++) {
        if (bdcmp(gDm.links.links[i].address, address) == 0) {
            failed = gDm.links.links[i].failedModes;
            link = &gDm.links.links[i];
            break;
        }
    }
    if (!link) {
        return;
    }
    for (i = 0; i < gDmServices.count; i++) {
        if (bdcmp(gDmServices.services[i].address, address) == 0) {
            for (j = 1; j <= gDmPower[0].app; j++) {
                if (gDmPower[j].id == gDmServices.services[i].id &&
                    (gDmPower[j].app == DM_ANY_APP || gDmPower[j].app == gDmServices.services[i].app)) {
                    break;
                }
            }
            allowed |= gDmPowerSpecs[gDmPower[j].spec].allowed;
            if (!(gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][0].mode & failed)) {
                wanted |= gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][0].mode;
                if (gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][0].mode > action) {
                    action = gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][0].mode;
                    time = gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][0].time;
                }
            } else if (!(gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][1].mode & failed)) {
                wanted |= gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][1].mode;
                if (gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][1].mode > action) {
                    action = gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][1].mode;
                    time = gDmPowerSpecs[gDmPower[j].spec].actions[gDmServices.services[i].state][1].time;
                }
            }
        }
    }
    if (LOW_MODES & action && !(allowed & action)) {
        action = LOW_MODES & allowed & wanted;
        if (!action) {
            time = 0;
        }
    }
    if (!isLate && time) {
        for (i = 0; i < DM_POWER_TIMERS; i++) {
            if (!gDm.powerTimers[i].isUsed) {
                gDm.powerTimers[i].isUsed = TRUE;
                bdcpy(gDm.powerTimers[i].address, address);
                gDm.powerTimers[i].timer.callback = &OnTimer;
                bta_sys_start_timer(&gDm.powerTimers[i].timer, 0, time);
                return;
            }
        }
        if (i == DM_POWER_TIMERS) {
            BTA_LOG(WARNING, LogMsg_0(BTA_TRACE | BT_TRACE_WARNING, "bta_dm_act no more pm timers"));
            return;
        }
    }
    if (action == DM_POWER_NONE) {
    } else if (action == DM_POWER_PARK) {
        link->triedModes = DM_POWER_PARK;
        Park(address);
    } else if (action == DM_POWER_SNIFF) {
        link->triedModes = DM_POWER_SNIFF;
        Sniff(address);
    } else if (action == DM_POWER_ACTIVE) {
        Activate(address);
    }
}

static u8 Park(BD_ADDR address) {
    u8 mode;

    BTM_ReadPowerMode(address, &mode);
    if (mode != BTM_POWER_PARK) {
        BTM_SetPowerMode(gDm.powerId, address, &gDmPowerModes[1]);
    }
    return TRUE;
}

static u8 Sniff(BD_ADDR address) {
    u8 mode;

    BTM_ReadPowerMode(address, &mode);
    if (mode != BTM_POWER_SNIFF) {
        BTM_SetPowerMode(gDm.powerId, address, &gDmPowerModes[0]);
    }
    return TRUE;
}

static void Activate(BD_ADDR address) {
    BtmPowerMode mode;

    mode.mode = BTM_POWER_ACTIVE;
    BTM_SetPowerMode(gDm.powerId, address, &mode);
}

static void OnStatus(BD_ADDR address, u8 status, u16 value, u8 error) {
    DmPowerStatus* message;

    if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
        message->header.event = DM_EVENT_POWER_STATUS;
        message->status = status;
        message->value = value;
        message->error = error;
        bdcpy(message->address, address);
        bta_sys_sendmsg(message);
    }
}

static void OnTimer(BtTimer* timer) {
    DmPowerTimer* message;
    u8 i;

    for (i = 0; i < DM_POWER_TIMERS; i++) {
        if (gDm.powerTimers[i].isUsed && &gDm.powerTimers[i].timer == timer) {
            gDm.powerTimers[i].isUsed = FALSE;
            break;
        }
    }
    if (i != DM_POWER_TIMERS) {
        if ((message = GKI_getbuf(sizeof(*message))) != NULL) {
            message->header.event = DM_EVENT_POWER_TIMER;
            bdcpy(message->address, gDm.powerTimers[i].address);
            bta_sys_sendmsg(message);
        }
    }
}

void bta_dm_pm_btm_status(DmMessage* message) {
    u8 i;

    for (i = 0; i < DM_POWER_TIMERS; i++) {
        if (gDm.powerTimers[i].isUsed && bdcmp(gDm.powerTimers[i].address, message->powerStatus.address) == 0) {
            bta_sys_stop_timer(&gDm.powerTimers[i].timer);
            gDm.powerTimers[i].isUsed = FALSE;
            break;
        }
    }
    switch (message->powerStatus.status) {
        case BTM_PM_STS_ACTIVE:
            if (message->powerStatus.error != 0) {
                // The mode that failed is not tried again
                for (i = 0; i < gDm.links.count; i++) {
                    if (bdcmp(gDm.links.links[i].address, message->powerStatus.address) == 0) {
                        if (!(gDm.links.links[i].triedModes & LOW_MODES)) {
                            return;
                        }
                        gDm.links.links[i].failedModes |= gDm.links.links[i].triedModes & LOW_MODES;
                        SetMode(message->powerStatus.address, FALSE);
                        return;
                    }
                }
                return;
            }
            SetMode(message->powerStatus.address, FALSE);
            break;
    }
}

void bta_dm_pm_timer(DmMessage* message) {
    SetMode(message->powerStatus.address, TRUE);
}
