#include "revolution/bte_app.h"

const DmConfig gDmConfig = {
    {0x40, 2, 4},
    BTM_POLICY_SWITCH | BTM_POLICY_HOLD | BTM_POLICY_SNIFF | BTM_POLICY_PARK,
    8192,
    5000,
};

const DmRoleConfig gDmDefaultRoles[] = {{0, 2, 1}, {14, 1, 2}, {14, 2, 2}, {18, DM_ANY_APP, 1}};

const DmCompressConfig gDmDefaultCompress[] = {
    {0, 5, 0}, {10, DM_ANY_APP, 1}, {8, DM_ANY_APP, 1}, {6, DM_ANY_APP, 1}, {7, DM_ANY_APP, 1}, {18, DM_ANY_APP, 2},
};

const DmPowerConfig gDmDefaultPower[] = {{0, 0, 0}};

const DmPowerSpec gDmDefaultPowerSpecs[] = {
    {3,
     {
         {{2, 5000}, {0, 0}},
         {{16, 0}, {0, 0}},
         {{0, 0}, {0, 0}},
         {{0, 0}, {0, 0}},
         {{0, 0}, {0, 0}},
         {{2, 5000}, {0, 0}},
         {{0, 0}, {0, 0}},
         {{0, 0}, {0, 0}},
         {{8, 5000}, {0, 0}},
     }},
};

const BtmPowerMode gDmDefaultPowerModes[] = {{400, 200, 4, 4, BTM_POWER_SNIFF}, {800, 400, 0, 0, BTM_POWER_PARK}};

DmRoleConfig* gDmRoles = (DmRoleConfig*)gDmDefaultRoles;
DmCompressConfig* gDmCompress = (DmCompressConfig*)gDmDefaultCompress;
DmPowerConfig* gDmPower = (DmPowerConfig*)gDmDefaultPower;
DmPowerSpec* gDmPowerSpecs = (DmPowerSpec*)gDmDefaultPowerSpecs;
BtmPowerMode* gDmPowerModes = (BtmPowerMode*)gDmDefaultPowerModes;
