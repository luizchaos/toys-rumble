#include "revolution/ax/AXInternal.h"

// Program of the DSP that mixes the voices. Extracted from the DOL.
__declspec(align(32)) u16 axDspSlave[] = {
#include "assets/revolution/ax/axDspSlave.typed.inc"
};
