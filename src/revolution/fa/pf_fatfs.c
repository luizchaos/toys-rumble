#include "revolution/fa_internal.h"

s32 FaFileSystemInit(u32 config, void* param) {
    return FaVolumeSetInit(config, param);
}
