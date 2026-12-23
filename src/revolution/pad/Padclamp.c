#include "math.h"
#include "revolution/pad.h"

// Range of values of each control. A stick is clamped either to an octagon, given by its reach along the axes (max) and
// along the diagonals (xy), or to a circle (radius). What is below the minimum counts as the center.
typedef struct ClampRegion {
    u8 minTrigger;
    u8 maxTrigger;
    s8 minStick;
    s8 maxStick;
    s8 xyStick;
    s8 minSubstick;
    s8 maxSubstick;
    s8 xySubstick;
    s8 radiusStick;
    s8 radiusSubstick;
} ClampRegion;

static const ClampRegion DefaultClampRegion = {30, 180, 15, 72, 40, 15, 59, 31, 56, 44};
static const ClampRegion MarginClampRegion = {30, 180, 15, 72, 47, 15, 59, 37, 62, 50};
static const ClampRegion NoMarginClampRegion = {0, 180, 0, 87, 62, 0, 74, 52, 80, 68};

static void ClampStick(s8* px, s8* py, s8 max, s8 xy, s8 min) {
    int x = *px;
    int y = *py;
    int signX;
    int signY;
    int reach;

    // Works on the first quadrant and puts the signs back at the end
    if (0 <= x) {
        signX = 1;
    } else {
        signX = -1;
        x = -x;
    }
    if (0 <= y) {
        signY = 1;
    } else {
        signY = -1;
        y = -y;
    }

    if (x <= min) {
        x = 0;
    } else {
        x -= min;
    }
    if (y <= min) {
        y = 0;
    } else {
        y -= min;
    }

    if (x == 0 && y == 0) {
        *px = *py = 0;
        return;
    }

    // Side of the octagon that the stick points to. Outside of it, moves the point back along its own direction.
    if (xy * y <= xy * x) {
        reach = xy * x + (max - xy) * y;
        if (xy * max < reach) {
            x = (s8)(xy * max * x / reach);
            y = (s8)(xy * max * y / reach);
        }
    } else {
        reach = xy * y + (max - xy) * x;
        if (xy * max < reach) {
            x = (s8)(xy * max * x / reach);
            y = (s8)(xy * max * y / reach);
        }
    }

    *px = (s8)(signX * x);
    *py = (s8)(signY * y);
}

static void ClampCircle(s8* px, s8* py, s8 radius, s8 min) {
    int x = *px;
    int y = *py;
    int squared;
    int length;

    if (-min < x && x < min) {
        x = 0;
    } else if (0 < x) {
        x -= min;
    } else {
        x += min;
    }
    if (-min < y && y < min) {
        y = 0;
    } else if (0 < y) {
        y -= min;
    } else {
        y += min;
    }

    squared = x * x + y * y;
    if (radius * radius < squared) {
        length = (f32)sqrt((f32)squared);
        x = (x * radius) / length;
        y = (y * radius) / length;
    }

    *px = (s8)x;
    *py = (s8)y;
}

static void ClampTrigger(u8* trigger, u8 min, u8 max) {
    if (*trigger <= min) {
        *trigger = 0;
    } else {
        if (max < *trigger) {
            *trigger = max;
        }
        *trigger -= min;
    }
}

void PADClamp(PADStatus* status) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++, status++) {
        if (status->err != PAD_ERR_NONE) {
            continue;
        }
        ClampStick(&status->stickX, &status->stickY, DefaultClampRegion.maxStick, DefaultClampRegion.xyStick,
                   DefaultClampRegion.minStick);
        ClampStick(&status->substickX, &status->substickY, DefaultClampRegion.maxSubstick,
                   DefaultClampRegion.xySubstick, DefaultClampRegion.minSubstick);
        ClampTrigger(&status->triggerLeft, DefaultClampRegion.minTrigger, DefaultClampRegion.maxTrigger);
        ClampTrigger(&status->triggerRight, DefaultClampRegion.minTrigger, DefaultClampRegion.maxTrigger);
    }
}

void PADClampCircle(PADStatus* status) {
    int i;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++, status++) {
        if (status->err != PAD_ERR_NONE) {
            continue;
        }
        ClampCircle(&status->stickX, &status->stickY, DefaultClampRegion.radiusStick, DefaultClampRegion.minStick);
        ClampCircle(&status->substickX, &status->substickY, DefaultClampRegion.radiusSubstick,
                    DefaultClampRegion.minSubstick);
        ClampTrigger(&status->triggerLeft, DefaultClampRegion.minTrigger, DefaultClampRegion.maxTrigger);
        ClampTrigger(&status->triggerRight, DefaultClampRegion.minTrigger, DefaultClampRegion.maxTrigger);
    }
}

void PADClamp2(PADStatus* status, u32 type) {
    int i;
    const ClampRegion* region;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++, status++) {
        if (status->err != PAD_ERR_NONE) {
            continue;
        }
        if (type == PAD_CLAMP_OCTA_WITH_MARGIN) {
            region = &MarginClampRegion;
        } else {
            region = &NoMarginClampRegion;
        }
        ClampStick(&status->stickX, &status->stickY, region->maxStick, region->xyStick, region->minStick);
        ClampStick(&status->substickX, &status->substickY, region->maxSubstick, region->xySubstick,
                   region->minSubstick);
    }
}

void PADClampCircle2(PADStatus* status, u32 type) {
    int i;
    const ClampRegion* region;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++, status++) {
        if (status->err != PAD_ERR_NONE) {
            continue;
        }
        if (type == PAD_CLAMP_CIRCLE_WITH_MARGIN) {
            region = &MarginClampRegion;
        } else {
            region = &NoMarginClampRegion;
        }
        ClampCircle(&status->stickX, &status->stickY, region->radiusStick, region->minStick);
        ClampCircle(&status->substickX, &status->substickY, region->radiusSubstick, region->minSubstick);
    }
}

void PADClampTrigger(PADStatus* status, u32 type) {
    int i;
    const ClampRegion* region;

    for (i = 0; i < PAD_MAX_CONTROLLERS; i++, status++) {
        if (status->err != PAD_ERR_NONE) {
            continue;
        }
        if (type == PAD_CLAMP_TRIGGER_WITH_MARGIN) {
            region = &MarginClampRegion;
        } else {
            region = &NoMarginClampRegion;
        }
        ClampTrigger(&status->triggerLeft, region->minTrigger, region->maxTrigger);
        ClampTrigger(&status->triggerRight, region->minTrigger, region->maxTrigger);
    }
}
