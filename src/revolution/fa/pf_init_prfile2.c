#include "revolution/fa_system.h"

int pf2_init_prfile2(s32 config, void* param) {
    s32 error = FaFileSystemInit(config, param);
    if (error == 0) {
        FaSystemInit();
    }
    return PFAPI_convertReturnValue(error);
}
