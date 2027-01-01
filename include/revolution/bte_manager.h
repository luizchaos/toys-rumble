#ifndef REVOLUTION_BTE_MANAGER_H
#define REVOLUTION_BTE_MANAGER_H

#include "revolution/bte_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

// The manager of the devices and of the security (BTM)

// Errors of the controller
enum {
    HCI_ERROR_AUTHENTICATION = 5,
    HCI_ERROR_NO_KEY = 6,
    HCI_ERROR_REJECTED_SECURITY = 0xE,
    HCI_ERROR_REJECTED_DEVICE = 0xF,
    HCI_ERROR_NO_PAIRING = 0x18,
    HCI_ERROR_NO_UNIT_KEY = 0x29,
};

void btm_init(void);
void btm_discovery_db_init(void);

u8 BTM_SetSecurityLevel(u8 isOut, char* name, u8 id, u8 level, u16 service, u32 protocol, u32 channel);

#ifdef __cplusplus
}
#endif

#endif
