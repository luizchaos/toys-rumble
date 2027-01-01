#include "nw4r/g3d_res.h"

namespace nw4r {
namespace g3d {

void ResVtxPos::SetArray() {
    if (IsValid()) {
        GXSetArray(GX_VA_POS, GetData(), ref().stride);
    }
}

void ResVtxPos::GetArray(const void** base, u8* stride) const {
    if (base != NULL) {
        *base = GetData();
    }
    if (stride) {
        *stride = ref().stride;
    }
}

void ResVtxPos::CopyTo(void* target) const {
    if (!IsValid()) {
        return;
    }
    u32 size = GetSize();
    detail::Copy32ByteBlocks(target, ptr(), size);
    DCStoreRange(target, size);
}

void ResVtxNrm::SetArray() {
    if (IsValid()) {
        GXSetArray(GX_VA_NRM, GetData(), ref().stride);
    }
}

void ResVtxNrm::GetArray(const void** base, u8* stride) const {
    if (base != NULL) {
        *base = GetData();
    }
    if (stride) {
        *stride = ref().stride;
    }
}

void ResVtxNrm::CopyTo(void* target) const {
    if (!IsValid()) {
        return;
    }
    u32 size = GetSize();
    detail::Copy32ByteBlocks(target, ptr(), size);
    DCStoreRange(target, size);
}

void ResVtxClr::SetArray(GXAttr attribute) {
    if (IsValid() && (attribute == GX_VA_CLR0 || attribute == GX_VA_CLR1)) {
        GXSetArray(attribute, GetData(), ref().stride);
    }
}

void ResVtxClr::GetArray(const void** base, u8* stride) const {
    if (base != NULL) {
        *base = GetData();
    }
    if (stride) {
        *stride = ref().stride;
    }
}

void ResVtxClr::CopyTo(void* target) const {
    if (!IsValid()) {
        return;
    }
    u32 size = GetSize();
    detail::Copy32ByteBlocks(target, ptr(), size);
    DCStoreRange(target, size);
}

void ResVtxTexCoord::GetArray(const void** base, u8* stride) const {
    if (base != NULL) {
        *base = GetData();
    }
    if (stride) {
        *stride = ref().stride;
    }
}

void ResVtxFurPos::SetArray(u16 layer) {
    if (IsValid()) {
        void* base = GetData(layer);
        GXSetArray(GX_VA_POS, base, ref().stride);
    }
}

void ResVtxPos::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = GetSize();
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

void ResVtxNrm::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = GetSize();
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

void ResVtxClr::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = GetSize();
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

void ResVtxTexCoord::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = GetSize();
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

void ResVtxFurVec::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = GetSize();
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

void ResVtxFurPos::DCStore(bool isSync) {
    void* base = &ref();
    u32 size = GetSize();
    if (isSync) {
        DC::StoreRange(base, size);
    } else {
        DC::StoreRangeNoSync(base, size);
    }
}

} // namespace g3d
} // namespace nw4r
