#pragma section const_type ".data"

#include "revolution/ax/AXInternal.h"

// Gains that the DSP applies when the sound gets too loud. Extracted from the DOL.
__declspec(align(32)) const u16 __AXCompressorTable[] = {
#include "assets/revolution/ax/__AXCompressorTable.typed.inc"
};
