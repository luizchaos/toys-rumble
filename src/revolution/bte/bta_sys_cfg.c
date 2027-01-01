#include "revolution/bte_internal.h"

const BtaConfig gBtaDefaultConfig = {GKI_MAILBOX_EVENT(2), 2, 1, BT_LEVEL_NONE};
BtaConfig* gBtaConfig = (BtaConfig*)&gBtaDefaultConfig;
