#include "revolution/bte_hid.h"

#include <string.h>

#define IDLE_TIMEOUT 60

// Between two modes it has to be active
u8 hidd_pm_set_now(BtmPowerMode* mode) {
    BtmPowerMode active = {0};
    u8 result = BTM_OK;

    if (gHidDevice.isPowerBusy ||
        (mode->mode == gHidDevice.power.mode &&
         (mode->mode == HIDD_POWER_ACTIVE ||
          (gHidDevice.power.interval >= mode->min && gHidDevice.power.interval <= mode->max)))) {
        gHidDevice.wantedPower.mode = HIDD_POWER_NONE;
        return TRUE;
    }

    switch (mode->mode) {
    case HIDD_POWER_ACTIVE:
        if (gHidDevice.power.mode == HIDD_POWER_SNIFF) {
            result = BTM_SetPowerMode(BTM_POWER_ONLY_ID, gHidDevice.host, &active);
            gHidDevice.isPowerBusy = TRUE;
        } else if (gHidDevice.power.mode == HIDD_POWER_PARK) {
            result = BTM_SetPowerMode(BTM_POWER_ONLY_ID, gHidDevice.host, &active);
            gHidDevice.isPowerBusy = TRUE;
        }
        break;
    case HIDD_POWER_SNIFF:
        if (gHidDevice.power.mode != HIDD_POWER_ACTIVE) {
            hidd_pm_set_now(&active);
        } else {
            result = BTM_SetPowerMode(BTM_POWER_ONLY_ID, gHidDevice.host, mode);
            gHidDevice.isPowerBusy = TRUE;
        }
        break;
    case HIDD_POWER_PARK:
        if (gHidDevice.power.mode != HIDD_POWER_ACTIVE) {
            hidd_pm_set_now(&active);
        } else {
            result = BTM_SetPowerMode(BTM_POWER_ONLY_ID, gHidDevice.host, mode);
            gHidDevice.isPowerBusy = TRUE;
        }
        break;
    }

    if (result == BTM_OK || result == BTM_STARTED) {
        return TRUE;
    }

    result += 55;
    if (gHidDevice.callback) {
        (*gHidDevice.callback)(HIDD_EVENT_POWER_FAILED, gHidDevice.activity, &result);
    }
    return FALSE;
}

u8 hidd_pm_set_power_mode(BtmPowerMode* mode) {
    memcpy(&gHidDevice.wantedPower, mode, sizeof(gHidDevice.wantedPower));
    return hidd_pm_set_now(mode);
}

void hidd_pm_proc_mode_change(u8 status, u8 mode, u16 interval) {
    if (!gHidDevice.isRegistered) {
        return;
    }

    gHidDevice.isPowerBusy = FALSE;
    if (status != 0) {
        if (gHidDevice.callback) {
            (*gHidDevice.callback)(HIDD_EVENT_POWER_FAILED, gHidDevice.activity, &status);
        }
        return;
    }

    gHidDevice.power.mode = mode;
    gHidDevice.power.interval = interval;
    if (gHidDevice.wantedPower.mode != HIDD_POWER_NONE) {
        if (gHidDevice.wantedPower.mode != gHidDevice.power.mode ||
            (gHidDevice.wantedPower.mode != HIDD_POWER_ACTIVE &&
             (gHidDevice.power.interval < gHidDevice.wantedPower.min ||
              gHidDevice.power.interval > gHidDevice.wantedPower.max))) {
            hidd_pm_set_now(&gHidDevice.wantedPower);
        } else {
            gHidDevice.wantedPower.mode = HIDD_POWER_NONE;
        }
    } else if (gHidDevice.power.mode == HIDD_POWER_ACTIVE) {
        hidd_pm_start();
    }

    if (gHidDevice.callback) {
        (*gHidDevice.callback)(HIDD_EVENT_POWER_MODE, mode, &interval);
    }
}

void hidd_pm_inact_timeout(void) {
    hidd_pm_set_power_mode(&gHidDevice.powerModes[HIDD_IS_IDLE]);
    gHidDevice.activity = HIDD_IS_IDLE;
}

u8 hidd_pm_start(void) {
    hidd_pm_set_power_mode(&gHidDevice.powerModes[HIDD_IS_ACTIVE]);
    gHidDevice.activity = HIDD_IS_ACTIVE;
    gHidDevice.idleTimer.param = (u32)&hidd_pm_inact_timeout;
    btu_start_timer(&gHidDevice.idleTimer, BTU_TIMER_USER, IDLE_TIMEOUT);
    return 0;
}
