#include "nw4r/g3d_res.h"

namespace nw4r {
namespace g3d {

namespace {

// The two versions of the files that the library reads
enum {
    REVISION = 3,
    OLD_REVISION = 1,
};

} // namespace

void ResPltt::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = ref().header.size;
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

bool ResPltt::CheckRevision() const {
    u32 revision = ref().revision;
    return revision == REVISION || revision == OLD_REVISION;
}

bool ResTex::GetTexObjParam(void** image, u16* width, u16* height, GXTexFmt* format, float* minLod,
                            float* maxLod, GXBool* mipmap) const {
    const ResTexData& data = ref();
    if (HasPalette()) {
        return false;
    }
    if (image != NULL) {
        *image = const_cast<void*>(GetTexData());
    }
    if (width != NULL) {
        *width = GetWidth();
    }
    if (height != NULL) {
        *height = GetHeight();
    }
    if (format != NULL) {
        *format = data.format;
    }
    if (minLod != NULL) {
        *minLod = data.minLod;
    }
    if (maxLod != NULL) {
        *maxLod = data.maxLod;
    }
    if (mipmap != NULL) {
        *mipmap = data.levelCount > 1;
    }
    return true;
}

bool ResTex::GetTexObjCIParam(void** image, u16* width, u16* height, GXCITexFmt* format, float* minLod,
                              float* maxLod, GXBool* mipmap) const {
    const ResTexData& data = ref();
    if (!HasPalette()) {
        return false;
    }
    if (image != NULL) {
        *image = const_cast<void*>(GetTexData());
    }
    if (width != NULL) {
        *width = GetWidth();
    }
    if (height != NULL) {
        *height = GetHeight();
    }
    if (format != NULL) {
        *format = data.paletteFormat;
    }
    if (minLod != NULL) {
        *minLod = data.minLod;
    }
    if (maxLod != NULL) {
        *maxLod = data.maxLod;
    }
    if (mipmap != NULL) {
        *mipmap = data.levelCount > 1;
    }
    return true;
}

bool ResTex::CheckRevision() const {
    u32 revision = ref().revision;
    return revision == REVISION || revision == OLD_REVISION;
}

void ResTex::Init() {
    ResTexData& data = ref();
    DC::FlushRangeNoSync(&data, data.header.size);
}

} // namespace g3d
} // namespace nw4r
