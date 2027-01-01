#include "nw4r/g3d.h"

namespace nw4r {
namespace g3d {

Fog::Fog(FogData* data) : ResCommon<FogData>(data) {}

void Fog::Init() {
    if (!IsValid()) {
        return;
    }
    FogData& data = ref();
    data.type = GX_FOG_NONE;
    data.start = 0.0f;
    data.end = 0.0f;
    data.near = 0.0f;
    data.far = 0.0f;
    data.color.r = data.color.g = data.color.b = data.color.a = 0;
    data.isAdjusted = FALSE;
    data.unused = 0;
    data.center = 0;
    for (int i = 0; i < 10; i++) {
        data.table.r[i] = 0;
    }
}

Fog Fog::CopyTo(register void* target) const {
    if (target != NULL && IsValid()) {
        register const FogData* source = ptr();
        register double value0, value1, value2, value3, value4, value5;

        asm {
            lfd value0, 0(source)
            stfd value0, 0(target)
            lfd value1, 8(source)
            stfd value1, 8(target)
            lfd value2, 16(source)
            stfd value2, 16(target)
            lfd value3, 24(source)
            stfd value3, 24(target)
            lfd value4, 32(source)
            stfd value4, 32(target)
            lfd value5, 40(source)
            stfd value5, 40(target)
        }
        return Fog(static_cast<FogData*>(target));
    }
    return Fog(NULL);
}

void Fog::SetFogRangeAdjParam(u16 width, u16 center, const math::MTX44& projection) {
    if (!IsValid()) {
        return;
    }
    FogData& data = ref();
    data.center = center;
    GXInitFogAdjTable(&data.table, width, projection);
}

// Sends the fog to the graphics processor
void Fog::SetGP() const {
    if (!IsValid()) {
        return;
    }
    const FogData& data = ref();
    if (data.type != GX_FOG_NONE) {
        GXSetFogRangeAdj(data.isAdjusted, data.center, &data.table);
    }
    GXSetFog(data.type, data.start, data.end, data.near, data.far, data.color);
}

} // namespace g3d
} // namespace nw4r
