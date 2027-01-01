#include "revolution/bte_manager_private.h"

#include <string.h>

// The search for the services that anyone can see

#define UUID_PUBLIC_GROUP 0x1002

void btm_discovery_db_init(void) {
    gBtm.search = (SdpSearch*)gBtm.discovery.memory;
    memset(&gBtm.discovery, 0, sizeof(gBtm.discovery));
    gBtm.discovery.uuids = 1;
    gBtm.discovery.uuid[0].size = 2;
    gBtm.discovery.uuid[0].value.uuid16 = UUID_PUBLIC_GROUP;
    SDP_InitDiscoveryDb(gBtm.search, BTM_DISCOVERY_SIZE, 1, gBtm.discovery.uuid, 0, NULL);
}

void btm_discovery_db_reset(void) {
    BtmCallback callback;

    btu_stop_timer(&gBtm.discovery.timer);
    if (gBtm.discovery.isActive) {
        gBtm.discovery.isActive = FALSE;
        callback = gBtm.discovery.callback;
        gBtm.discovery.callback = NULL;
        if (callback) {
            callback(NULL);
        }
    }
    btm_discovery_db_init();
}

void btm_discovery_timeout(void) {}
