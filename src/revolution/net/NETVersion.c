#include "revolution/net.h"

static const char* sVersion = "<< REX-PPC 2.4.255.0 (RevoEX-2.4) REL 090609111526 >>";

// Nothing calls it, but the version has to be in the program
#pragma force_active on
const char* NETGetRexPPCVersionPrintable(void) {
    return sVersion;
}
#pragma force_active reset
