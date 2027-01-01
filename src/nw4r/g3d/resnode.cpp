#include "nw4r/g3d_res.h"

namespace nw4r {
namespace g3d {

// Puts the values of the node in the parts that the animation does not have
void ResNode::PatchChrAnmResult(ChrAnmResult* result) const {
    if (!IsValid()) {
        return;
    }
    const ResNodeData& data = ref();
    u32 flags = result->flags;

    if (flags & ChrAnmResult::FLAG_PATCH_SCALE) {
        if (data.flags & ResNodeData::FLAG_SCALE_ONE) {
            flags |= ChrAnmResult::FLAG_SCALE_ONE | ChrAnmResult::FLAG_SCALE_UNIFORM;
            result->scale.z = 1.0f;
            result->scale.y = 1.0f;
            result->scale.x = 1.0f;
        } else {
            u32 scaleFlags = flags & ~ChrAnmResult::FLAG_SCALE_UNIFORM;
            if (data.flags & ResNodeData::FLAG_SCALE_UNIFORM) {
                scaleFlags = flags | ChrAnmResult::FLAG_SCALE_UNIFORM;
            }
            flags = scaleFlags & ~(ChrAnmResult::FLAG_SCALE_ONE | ChrAnmResult::FLAG_MTX_IDENT);
            result->scale = static_cast<const math::VEC3&>(data.scale);
        }
    }

    if (flags & ChrAnmResult::FLAG_PATCH_ROT) {
        math::VEC3 translation(result->transform[0][3], result->transform[1][3], result->transform[2][3]);
        if (data.flags & ResNodeData::FLAG_ROTATION_ZERO) {
            math::MTX34Identity(&result->transform);
            flags |= ChrAnmResult::FLAG_ROT_ZERO;
        } else {
            math::MTX34RotXYZDeg(&result->transform, data.rotation.x, data.rotation.y, data.rotation.z);
            flags &= ~(ChrAnmResult::FLAG_ROT_ZERO | ChrAnmResult::FLAG_ROT_TRANS_ZERO | ChrAnmResult::FLAG_MTX_IDENT);
        }
        flags |= ChrAnmResult::FLAG_ROT_RAW_FMT;
        result->transform.m[0][3] = translation.x;
        result->transform.m[1][3] = translation.y;
        result->transform.m[2][3] = translation.z;
    }

    if (flags & ChrAnmResult::FLAG_PATCH_TRANS) {
        if (data.flags & ResNodeData::FLAG_TRANSLATION_ZERO) {
            flags |= ChrAnmResult::FLAG_TRANS_ZERO;
            result->transform.m[2][3] = 0.0f;
            result->transform.m[1][3] = 0.0f;
            result->transform.m[0][3] = 0.0f;
        } else {
            flags &=
                ~(ChrAnmResult::FLAG_TRANS_ZERO | ChrAnmResult::FLAG_ROT_TRANS_ZERO | ChrAnmResult::FLAG_MTX_IDENT);
            result->transform.m[0][3] = data.translation.x;
            result->transform.m[1][3] = data.translation.y;
            result->transform.m[2][3] = data.translation.z;
        }
    }

    if ((flags & ChrAnmResult::FLAG_ROT_ZERO) && (flags & ChrAnmResult::FLAG_TRANS_ZERO)) {
        flags |= ChrAnmResult::FLAG_ROT_TRANS_ZERO;
        if (flags & ChrAnmResult::FLAG_SCALE_ONE) {
            flags |= ChrAnmResult::FLAG_MTX_IDENT;
        }
    }
    result->flags =
        flags & ~(ChrAnmResult::FLAG_PATCH_SCALE | ChrAnmResult::FLAG_PATCH_ROT | ChrAnmResult::FLAG_PATCH_TRANS);
}

// The position of the node without an animation
void ResNode::CalcChrAnmResult(ChrAnmResult* result) const {
    if (!IsValid()) {
        return;
    }
    const ResNodeData& data = ref();
    u32 flags = 0;

    if (data.flags & ResNodeData::FLAG_SCALE_ONE) {
        flags |= ChrAnmResult::FLAG_SCALE_ONE | ChrAnmResult::FLAG_SCALE_UNIFORM;
        result->scale.z = 1.0f;
        result->scale.y = 1.0f;
        result->scale.x = 1.0f;
    } else {
        if (data.flags & ResNodeData::FLAG_SCALE_UNIFORM) {
            flags |= ChrAnmResult::FLAG_SCALE_UNIFORM;
        }
        result->scale = static_cast<const math::VEC3&>(data.scale);
    }

    if (data.flags & ResNodeData::FLAG_ROTATION_ZERO) {
        PSMTXIdentity(result->transform);
        flags |= ChrAnmResult::FLAG_ROT_ZERO;
    } else {
        result->rotation = math::VEC3(data.rotation);
        math::MTX34RotXYZDeg(&result->transform, data.rotation.x, data.rotation.y, data.rotation.z);
    }

    if (data.flags & ResNodeData::FLAG_TRANSLATION_ZERO) {
        flags |= ChrAnmResult::FLAG_TRANS_ZERO;
    } else {
        result->transform.m[0][3] = data.translation.x;
        result->transform.m[1][3] = data.translation.y;
        result->transform.m[2][3] = data.translation.z;
    }

    if (flags & ChrAnmResult::FLAG_ROT_ZERO) {
        if (flags & ChrAnmResult::FLAG_TRANS_ZERO) {
            flags |= ChrAnmResult::FLAG_ROT_TRANS_ZERO;
            if (flags & ChrAnmResult::FLAG_SCALE_ONE) {
                flags |= ChrAnmResult::FLAG_MTX_IDENT;
            }
        }
    }
    flags |= ChrAnmResult::FLAG_ROT_RAW_FMT;
    flags |= ChrAnmResult::FLAG_ANM_EXISTS;
    if (data.flags & ResNodeData::FLAG_SSC_APPLY) {
        flags |= ChrAnmResult::FLAG_SSC_APPLY;
    }
    if (data.flags & ResNodeData::FLAG_SSC_PARENT) {
        flags |= ChrAnmResult::FLAG_SSC_PARENT;
    }
    result->flags = flags;
}

ResUserData ResNode::GetResUserData() {
    return GetObject<ResUserData>(ref().userDataOffset);
}

} // namespace g3d
} // namespace nw4r
