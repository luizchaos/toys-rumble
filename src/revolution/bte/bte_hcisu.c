#include "revolution/bte_internal.h"

BtUsbIds* gBtTransportIds;
BtTransport* gBtTransport;

void bte_hcisu_send(BT_HDR* message, u16 event) {
    message->event = event;
    if (gBtTransport) {
        gBtTransport->send(message);
    } else {
        GKI_freebuf(message);
    }
}

void bte_hcisu_task(u32 param) {
    if (gBtTransport) {
        if (gBtTransport->init) {
            gBtTransport->init(GKI_TASK, 1, 0x800);
        }
        if (gBtTransport->open) {
            gBtTransport->open(gBtTransportIds);
        }
    }
}

void bte_hcisu_close(void) {
    if (gBtTransport) {
        if (gBtTransport->close) {
            gBtTransport->close();
        }
    }
}

void bta_ci_hci_msg_handler(void* message) {
    GKI_send_msg(GKI_TASK, 0, message);
}
