#include <revolution/fa.h>

s32 pf2_fsetclstlink(PF_FILE* file, u32 mode, PF_CLUSTER_LINK* link) {
    return PFAPI_convertReturnValue(PFFILE_fsetclstlink(file, mode, link));
}
