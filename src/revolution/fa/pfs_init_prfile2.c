#include "revolution/fa_system.h"

s32 FaRequestInitLibrary(s32 config, void* param) {
    return pf2_init_prfile2(config, param);
}
