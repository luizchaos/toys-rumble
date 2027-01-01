#include "revolution/bte_internal.h"
#include "revolution/bte_l2cap.h"

// Packets of the USB port. UUSB_Read gives nothing: the real data comes in the callbacks of the port.

#define COMMAND_HEADER_SIZE 3
#define ACL_HEADER_SIZE 4
#define SCO_HEADER_SIZE 3
#define EVENT_HEADER_SIZE 2

#define TYPE_COMMAND 1
#define TYPE_ACL 2
#define TYPE_SCO 3
#define TYPE_EVENT 4

#define READ_PORTS 3

#define PORT_CLOSED 0
#define PORT_OPEN 2

enum {
    READ_START,
    READ_HEADER,
    SKIP_HEADER,
    READ_DATA,
    SKIP_DATA,
};

typedef struct UsbHost {
    BT_HDR* messages[READ_PORTS];
    u16 sizes[READ_PORTS];
    u16 headerOffset;
    u8 types[READ_PORTS];
    u8 lowSizes[READ_PORTS];
    u8 states[READ_PORTS];
    u8 _1D;
    u8 state;
    u8 task;
    u8 mailbox;
} UsbHost;

void hcisu_h2_init(u8 task, u8 mailbox, u16 headerOffset);
u8 hcisu_h2_open(BtUsbIds* ids);
void hcisu_h2_close(void);
u8 hcisu_h2_send(BT_HDR* message);
u32 hcisu_h2_handle_event(u16 event);

const BtTransport gBtUsbTransport = {
    hcisu_h2_init, hcisu_h2_open, hcisu_h2_close, hcisu_h2_send, hcisu_h2_handle_event,
};

static UsbHost sHost;

// By type
static const u8 kHeaderSizes[] = {COMMAND_HEADER_SIZE, ACL_HEADER_SIZE, SCO_HEADER_SIZE, EVENT_HEADER_SIZE};
static const u16 kEvents[] = {BT_EVENT_HCI_ERROR, BT_EVENT_ACL_DATA, BT_EVENT_SCO_DATA, BT_EVENT_HCI};

void hcisu_h2_usb_cback(u8 event, s8 status) {
    switch (event) {
    case UUSB_ON_OPEN:
        break;
    case UUSB_ON_CLOSE:
        bta_usb_close_evt(status);
        break;
    }
}

u16 hcisu_h2_receive_msg(u16 port, UsbHost* host) {
    u16 readSize = 0;
    u8 byte;
    u16 messageSize;
    u16 size;
    u8 isComplete;
    u16 usbPort;
    if (host->state != PORT_OPEN) {
        return 0;
    }
    usbPort = (u16)(port + 1);
    while (TRUE) {
        if (UUSB_Read((u8)usbPort, &byte, 1) == 0) {
            break;
        }
        readSize++;
        isComplete = FALSE;
        switch (host->states[port]) {
        case READ_START:
            if (usbPort == UUSB_EVENT) {
                host->messages[port] = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_COMMAND);
                host->types[port] = TYPE_EVENT;
            } else if (usbPort == UUSB_ACL) {
                host->messages[port] = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_ACL);
                host->types[port] = TYPE_ACL;
            } else if (usbPort == UUSB_SCO) {
                host->messages[port] = (BT_HDR*)GKI_getpoolbuf(GKI_POOL_SMALL);
                host->types[port] = TYPE_SCO;
            } else {
                break;
            }
            if (host->messages[port]) {
                host->messages[port]->len = 0;
                host->messages[port]->event = kEvents[host->types[port] - 1];
                host->messages[port]->offset = 0;
                host->states[port] = READ_HEADER;
            } else {
                HCI_LOG(ERROR,
                        LogMsg_0(HCI_TRACE | BT_TRACE_ERROR,
                                 "HCIS: Unable to allocate buffer for incoming HCI message."));
                host->states[port] = SKIP_HEADER;
            }
            host->sizes[port] = kHeaderSizes[host->types[port] - 1];
        case READ_HEADER:
            *((u8*)(host->messages[port] + 1) + host->messages[port]->len++) = byte;
            if (--host->sizes[port] == 0) {
                messageSize = byte;
                if (host->types[port] == TYPE_ACL) {
                    messageSize = (u16)((messageSize << 8) + host->lowSizes[port]);
                    if ((host->messages[port] = l2cap_link_chk_pkt_start(host->messages[port])) == NULL) {
                        host->sizes[port] = messageSize;
                        if (messageSize == 0) {
                            host->states[port] = READ_START;
                        } else {
                            host->states[port] = SKIP_DATA;
                        }
                        break;
                    }
                }
                host->sizes[port] = messageSize;
                if (sizeof(BT_HDR) + kHeaderSizes[host->types[port] - 1] + messageSize >
                    GKI_get_buf_size(host->messages[port])) {
                    GKI_freebuf(host->messages[port]);
                    host->messages[port] = NULL;
                    host->states[port] = SKIP_DATA;
                    HCI_LOG(ERROR,
                            LogMsg_0(HCI_TRACE | BT_TRACE_ERROR, "HCIS: Invalid length for incoming HCI message."));
                    break;
                }
                if (messageSize != 0) {
                    host->states[port] = READ_DATA;
                } else {
                    isComplete = TRUE;
                    host->states[port] = READ_START;
                }
            } else {
                host->lowSizes[port] = byte;
            }
            break;
        case SKIP_HEADER:
            if (--host->sizes[port] == 0) {
                messageSize = byte;
                if (host->types[port] == TYPE_ACL) {
                    messageSize = (u16)((messageSize << 8) + host->lowSizes[port]);
                }
                host->sizes[port] = messageSize;
                host->states[port] = SKIP_DATA;
            } else {
                host->lowSizes[port] = byte;
            }
            break;
        case READ_DATA:
            *((u8*)(host->messages[port] + 1) + host->messages[port]->len++) = byte;
            host->sizes[port]--;
            size = UUSB_Read((u8)(port + 1), (u8*)(host->messages[port] + 1) + host->messages[port]->len,
                             host->sizes[port]);
            host->messages[port]->len += size;
            host->sizes[port] -= size;
            readSize += size;
            if (host->sizes[port] == 0) {
                if (host->types[port] == TYPE_ACL && !l2cap_link_chk_pkt_end()) {
                    host->states[port] = READ_START;
                } else {
                    isComplete = TRUE;
                    host->states[port] = READ_START;
                }
            }
            break;
        case SKIP_DATA:
            if (--host->sizes[port] == 0) {
                host->states[port] = READ_START;
            }
            break;
        }
        if (isComplete) {
            GKI_send_msg(sHost.task, 0, host->messages[port]);
            host->messages[port] = NULL;
        }
    }
    return readSize;
}

// Splits the data that does not fit in a packet
void hcisu_h2_send_msg_now(UsbHost* host, BT_HDR* message) {
    u16 handle;
    u8* data = BT_DATA(message);
    u8 port;
    if (message->event == BT_EVENT_TO_ACL) {
        port = UUSB_ACL;
    } else if (message->event == BT_EVENT_TO_SCO) {
        port = UUSB_SCO;
    } else if (message->event == BT_EVENT_TO_COMMAND) {
        port = UUSB_COMMAND;
    }
    if (message->event == BT_EVENT_TO_ACL && message->len > gBtu.aclPacketSize) {
        handle = (u16)(data[0] + (u16)(data[1] << 8));
        data += 2;
        handle = (u16)((handle & 0xCFFF) | 0x1000);
        while (message->len > gBtu.aclPacketSize) {
            UUSB_Write(port, data, gBtu.aclPacketSize, message);
            message->offset += gBtu.aclDataSize;
            message->len -= gBtu.aclDataSize;
            data = BT_DATA(message);
            BT_PUT16(data, handle);
            if (message->len > gBtu.aclPacketSize) {
                BT_PUT16(data, gBtu.aclDataSize);
            } else {
                BT_PUT16(data, message->len - ACL_HEADER_SIZE);
            }
            if (message->layer_specific && --message->layer_specific == 0) {
                message->event = BT_EVENT_SEGMENTS_SENT;
                GKI_send_msg(sHost.task, 0, message);
                return;
            }
        }
    }
    UUSB_Write(port, data, message->len, message);
    GKI_freebuf(message);
}

void hcisu_h2_send_msg(UsbHost* host, BT_HDR* message) {
    hcisu_h2_send_msg_now(host, message);
}

void hcisu_h2_init(u8 task, u8 mailbox, u16 headerOffset) {
    sHost.state = PORT_CLOSED;
    sHost.states[0] = READ_START;
    sHost.states[1] = READ_START;
    sHost.states[2] = READ_START;
    sHost.task = task;
    sHost.mailbox = mailbox;
    sHost.headerOffset = headerOffset;
}

u8 hcisu_h2_open(BtUsbIds* ids) {
    UusbConfig config;
    config.flags = 0;
    config.vendor = ids->vendor;
    config.product = ids->product;
    config.task = sHost.task;
    sHost.state = PORT_OPEN;
    UUSB_Register(&config);
    UUSB_Open(&config, hcisu_h2_usb_cback);
    return TRUE;
}

void hcisu_h2_close(void) {
    sHost.state = PORT_CLOSED;
    UUSB_Close();
    UUSB_Unregister();
}

u8 hcisu_h2_send(BT_HDR* message) {
    hcisu_h2_send_msg(&sHost, message);
    return TRUE;
}

u32 hcisu_h2_handle_event(u16 event) {
    hcisu_h2_receive_msg((u16)(event - sizeof(BT_HDR) - sHost.headerOffset), &sHost);
    return 0;
}
