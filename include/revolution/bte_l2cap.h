#ifndef REVOLUTION_BTE_L2CAP_H
#define REVOLUTION_BTE_L2CAP_H

#include "revolution/bte_internal.h"

#ifdef __cplusplus
extern "C" {
#endif

BT_HDR* l2cap_link_chk_pkt_start(BT_HDR* message);
u8 l2cap_link_chk_pkt_end(void);

#ifdef __cplusplus
}
#endif

#endif
