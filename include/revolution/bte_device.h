#ifndef REVOLUTION_BTE_DEVICE_H
#define REVOLUTION_BTE_DEVICE_H

#include "revolution/bte_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BTA_DEVICE_DISABLE BTA_EVENT(BTA_ID_DEVICE, 1)

void bta_dm_immediate_disable(void);

#ifdef __cplusplus
}
#endif

#endif
