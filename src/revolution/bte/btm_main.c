#include "revolution/bte_manager_private.h"

#include <string.h>

Btm gBtm;

#define SECURITY_BY_SERVICE 2

void btm_init(void) {
    memset(&gBtm, 0, sizeof(gBtm));
    gBtm.traceLevel = BT_LEVEL_NONE;
    btm_inq_db_init();
    btm_acl_init();
    btm_sec_init(SECURITY_BY_SERVICE);
    btm_sco_init();
    btm_dev_init();
}
