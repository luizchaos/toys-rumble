#include "revolution/bte_internal.h"

void bta_sys_rm_register(BtaConnCallback callback) {
    gBtaSystem.roleCallback = callback;
}

void bta_sys_compress_register(BtaConnCallback callback) {
    gBtaSystem.compressCallback = callback;
}

void bta_sys_pm_register(BtaConnCallback callback) {
    gBtaSystem.powerCallback = callback;
}

void bta_sys_conn_open(u8 id, u8 app, BD_ADDR address) {
    if (gBtaSystem.roleCallback) {
        (*gBtaSystem.roleCallback)(BTA_CONN_OPEN, id, app, address);
    }
    if (gBtaSystem.powerCallback) {
        (*gBtaSystem.powerCallback)(BTA_CONN_OPEN, id, app, address);
    }
    if (gBtaSystem.compressCallback) {
        (*gBtaSystem.compressCallback)(BTA_CONN_OPEN, id, app, address);
    }
}

void bta_sys_conn_close(u8 id, u8 app, BD_ADDR address) {
    if (gBtaSystem.roleCallback) {
        (*gBtaSystem.roleCallback)(BTA_CONN_CLOSE, id, app, address);
    }
    if (gBtaSystem.powerCallback) {
        (*gBtaSystem.powerCallback)(BTA_CONN_CLOSE, id, app, address);
    }
    if (gBtaSystem.compressCallback) {
        (*gBtaSystem.compressCallback)(BTA_CONN_CLOSE, id, app, address);
    }
}

void bta_sys_sco_close(u8 id, u8 app, BD_ADDR address) {
    if (gBtaSystem.powerCallback) {
        (*gBtaSystem.powerCallback)(BTA_SCO_CLOSE, id, app, address);
    }
}

void bta_sys_idle(u8 id, u8 app, BD_ADDR address) {
    if (gBtaSystem.powerCallback) {
        (*gBtaSystem.powerCallback)(BTA_CONN_IDLE, id, app, address);
    }
}

void bta_sys_busy(u8 id, u8 app, BD_ADDR address) {
    if (gBtaSystem.powerCallback) {
        (*gBtaSystem.powerCallback)(BTA_CONN_BUSY, id, app, address);
    }
}
