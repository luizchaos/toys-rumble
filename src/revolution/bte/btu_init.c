#include "revolution/bte_manager.h"
#include "revolution/bte_sdp.h"

#include <string.h>

const BD_ADDR BT_BD_ANY = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

void btu_init_core(void) {
    btm_init();
    l2c_init();
    sdp_init();
    btm_discovery_db_init();
}

void BTE_Init(void) {
    memset(&gBtu, 0, sizeof(gBtu));
    gBtu.aclPacketSize = L2C_DEFAULT_MTU + 4;
    gBtu.commandWindow = 1;
}
