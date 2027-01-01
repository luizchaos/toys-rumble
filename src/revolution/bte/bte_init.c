#include "revolution/bte_internal.h"

void RFCOMM_Init(void);
void GAP_Init(void);
void HID_DevInit(void);
void HID_HostInit(void);

void BTE_InitStack(void) {
    RFCOMM_Init();
    GAP_Init();
    HID_DevInit();
    HID_HostInit();
}
