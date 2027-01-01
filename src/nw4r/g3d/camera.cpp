#include "nw4r/g3d.h"

namespace nw4r {
namespace g3d {

Camera::Camera(CameraData* data) : ResCommon<CameraData>(data) {}

void Camera::Init() {
    const GXRenderModeObj* mode = G3DState::GetRenderModeObj();
    Init(mode->fbWidth, mode->efbHeight, mode->fbWidth, mode->xfbHeight, mode->viWidth, mode->viHeight);
}

void Camera::Init(u16 efbWidth, u16 efbHeight, u16 xfbWidth, u16 xfbHeight, u16 viWidth, u16 viHeight) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.flags = CameraData::FLAG_LOOKAT | CameraData::FLAG_PERSPECTIVE;
    data.position.x = 0.0f;
    data.position.y = 0.0f;
    data.position.z = 15.0f;
    data.up.x = 0.0f;
    data.up.y = 1.0f;
    data.up.z = 0.0f;
    data.target.x = 0.0f;
    data.target.y = 0.0f;
    data.target.z = 0.0f;
    data.rotation.x = 0.0f;
    data.rotation.y = 0.0f;
    data.rotation.z = 0.0f;
    data.twist = 0.0f;
    data.projection = GX_PERSPECTIVE;
    data.fovY = 60.0f;
    data.aspect = 4.0f / 3.0f;
    data.near = 0.1f;
    data.far = 1000.0f;
    data.top = 0.0f;
    data.bottom = static_cast<float>(viHeight);
    data.left = 0.0f;
    data.right = static_cast<float>(viWidth);
    data.lightScaleS = 0.5f;
    data.lightScaleT = 0.5f;
    data.lightTransS = 0.5f;
    data.lightTransT = 0.5f;
    data.viewportOrigin.x = 0.0f;
    data.viewportOrigin.y = 0.0f;
    data.viewportSize.x = static_cast<float>(xfbWidth);
    data.viewportSize.y = static_cast<float>(xfbHeight);
    data.viewportNear = 0.0f;
    data.viewportFar = 1.0f;
    data.scissorX = 0;
    data.scissorY = 0;
    data.scissorWidth = efbWidth;
    data.scissorHeight = efbHeight;
    data.scissorOffsetX = 0;
    data.scissorOffsetY = 0;
}

void Camera::SetPosition(float x, float y, float z) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.position.x = x;
    data.position.y = y;
    data.position.z = z;
    data.flags &= ~CameraData::FLAG_CAMERA_READY;
}

void Camera::SetPosition(const math::VEC3& position) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.position = position;
    data.flags &= ~CameraData::FLAG_CAMERA_READY;
}

void Camera::GetPosition(math::VEC3* position) const {
    if (position == NULL) {
        return;
    }
    if (!IsValid()) {
        return;
    }
    *position = ref().position;
}

void Camera::SetPosture(const PostureInfo& posture) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    switch (posture.type) {
    case POSTURE_LOOKAT: {
        if (data.flags & CameraData::FLAG_LOOKAT) {
            if (!(posture.up != data.up) && !(posture.target != data.target)) {
                return;
            }
        }
        data.flags &= ~(CameraData::FLAG_LOOKAT | CameraData::FLAG_ROTATE | CameraData::FLAG_AIM);
        data.flags |= CameraData::FLAG_LOOKAT;
        data.up = posture.up;
        data.target = posture.target;
        data.flags &= ~CameraData::FLAG_CAMERA_READY;
        break;
    }
    case POSTURE_ROTATE: {
        if (data.flags & CameraData::FLAG_ROTATE) {
            if (!(posture.rotation != data.rotation)) {
                return;
            }
        }
        data.flags &= ~(CameraData::FLAG_LOOKAT | CameraData::FLAG_ROTATE | CameraData::FLAG_AIM);
        data.flags |= CameraData::FLAG_ROTATE;
        data.rotation = posture.rotation;
        data.flags &= ~CameraData::FLAG_CAMERA_READY;
        break;
    }
    case POSTURE_AIM: {
        if (data.flags & CameraData::FLAG_AIM) {
            if (!(posture.target != data.target) && posture.twist == data.twist) {
                return;
            }
        }
        data.flags &= ~(CameraData::FLAG_LOOKAT | CameraData::FLAG_ROTATE | CameraData::FLAG_AIM);
        data.flags |= CameraData::FLAG_AIM;
        data.target = posture.target;
        data.twist = posture.twist;
        data.flags &= ~CameraData::FLAG_CAMERA_READY;
        break;
    }
    default: {
        break;
    }
    }
}

void Camera::GetPosture(PostureInfo* posture) const {
    if (posture == NULL) {
        return;
    }
    if (!IsValid()) {
        return;
    }
    const CameraData& data = ref();
    if (data.flags & CameraData::FLAG_LOOKAT) {
        posture->type = POSTURE_LOOKAT;
        posture->up = data.up;
        posture->target = data.target;
    } else if (data.flags & CameraData::FLAG_ROTATE) {
        posture->type = POSTURE_ROTATE;
        posture->rotation = data.rotation;
    } else {
        posture->type = POSTURE_AIM;
        posture->target = data.target;
        posture->twist = data.twist;
    }
}

void Camera::SetCameraMtxDirectly(const math::MTX34& mtx) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    math::MTX34Copy(&data.cameraMtx, &mtx);
    data.flags |= CameraData::FLAG_CAMERA_READY;
}

void Camera::SetPerspective(float fovY, float aspect, float near, float far) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.projection = GX_PERSPECTIVE;
    data.fovY = fovY;
    data.aspect = aspect;
    data.near = near;
    data.far = far;
    data.flags &= ~(CameraData::FLAG_FRUSTUM | CameraData::FLAG_PERSPECTIVE | CameraData::FLAG_ORTHO |
                    CameraData::FLAG_PROJECTION_READY);
    data.flags |= CameraData::FLAG_PERSPECTIVE;
}

void Camera::SetFrustum(float top, float bottom, float left, float right, float near, float far) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.projection = GX_PERSPECTIVE;
    data.top = top;
    data.bottom = bottom;
    data.left = left;
    data.right = right;
    data.near = near;
    data.far = far;
    data.flags &= ~(CameraData::FLAG_FRUSTUM | CameraData::FLAG_PERSPECTIVE | CameraData::FLAG_ORTHO |
                    CameraData::FLAG_PROJECTION_READY);
    data.flags |= CameraData::FLAG_FRUSTUM;
}

void Camera::SetOrtho(float top, float bottom, float left, float right, float near, float far) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.projection = GX_ORTHOGRAPHIC;
    data.top = top;
    data.bottom = bottom;
    data.left = left;
    data.right = right;
    data.near = near;
    data.far = far;
    data.flags &= ~(CameraData::FLAG_FRUSTUM | CameraData::FLAG_PERSPECTIVE | CameraData::FLAG_ORTHO |
                    CameraData::FLAG_PROJECTION_READY);
    data.flags |= CameraData::FLAG_ORTHO;
}

void Camera::SetProjectionMtxDirectly(const math::MTX44* mtx) {
    if (mtx != NULL && IsValid()) {
        CameraData& data = ref();
        math::MTX44Copy(&data.projectionMtx, mtx);
        data.flags |= CameraData::FLAG_PROJECTION_READY;
    }
}

void Camera::SetTexMtxParam(float scaleS, float scaleT, float transS, float transT) {
    if (IsValid()) {
        CameraData& data = ref();
        data.lightScaleS = scaleS;
        data.lightScaleT = scaleT;
        data.lightTransS = transS;
        data.lightTransT = transT;
    }
}

void Camera::SetScissor(u32 x, u32 y, u32 width, u32 height) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.scissorX = x;
    data.scissorY = y;
    data.scissorWidth = width;
    data.scissorHeight = height;
}

void Camera::SetScissorBoxOffset(s32 x, s32 y) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.scissorOffsetX = x;
    data.scissorOffsetY = y;
}

void Camera::SetViewport(float x, float y, float width, float height) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.viewportOrigin.x = x;
    data.viewportOrigin.y = y;
    data.viewportSize.x = width;
    data.viewportSize.y = height;
    SetScissor(static_cast<u32>(x), static_cast<u32>(y), static_cast<u32>(width), static_cast<u32>(height));
}

void Camera::SetViewportZRange(float near, float far) {
    if (!IsValid()) {
        return;
    }
    CameraData& data = ref();
    data.viewportNear = near;
    data.viewportFar = far;
}

void Camera::GetViewport(float* x, float* y, float* width, float* height, float* near, float* far) const {
    if (!IsValid()) {
        return;
    }
    const CameraData& data = ref();
    if (x != NULL) {
        *x = data.viewportOrigin.x;
    }
    if (y != NULL) {
        *y = data.viewportOrigin.y;
    }
    if (width != NULL) {
        *width = data.viewportSize.x;
    }
    if (height != NULL) {
        *height = data.viewportSize.y;
    }
    if (near != NULL) {
        *near = data.viewportNear;
    }
    if (far != NULL) {
        *far = data.viewportFar;
    }
}

void Camera::Project(math::VEC3* result, const math::VEC3& position) const {
    if (result == NULL) {
        return;
    }
    math::MTX34 cameraMtx;
    math::MTX44 projectionMtx;
    float viewport[6];
    float projection[7];
    GetCameraMtx(&cameraMtx);
    GetProjectionMtx(&projectionMtx);

    // The seven numbers that are not constants
    projection[0] = GetProjectionType();
    projection[1] = projectionMtx.m[0][0];
    projection[3] = projectionMtx.m[1][1];
    projection[5] = projectionMtx.m[2][2];
    projection[6] = projectionMtx.m[2][3];
    if (projection[0] == 1.0f) {
        projection[2] = projectionMtx.m[0][3];
        projection[4] = projectionMtx.m[1][3];
    } else {
        projection[2] = projectionMtx.m[0][2];
        projection[4] = projectionMtx.m[1][2];
    }

    GetViewport(&viewport[0], &viewport[1], &viewport[2], &viewport[3], &viewport[4], &viewport[5]);
    ::GXProject(position.x, position.y, position.z, cameraMtx, projection, viewport, &result->x, &result->y,
                &result->z);
}

void Camera::GetCameraMtx(math::MTX34* mtx) const {
    if (mtx && IsValid()) {
        const CameraData& data = ref();
        if (!(data.flags & CameraData::FLAG_CAMERA_READY)) {
            UpdateCameraMtx();
        }
        math::MTX34Copy(mtx, &data.cameraMtx);
    }
}

void Camera::GetProjectionMtx(math::MTX44* mtx) const {
    if (mtx && IsValid()) {
        const CameraData& data = ref();
        if (!(data.flags & CameraData::FLAG_PROJECTION_READY)) {
            UpdateProjectionMtx();
        }
        math::MTX44Copy(mtx, &data.projectionMtx);
    }
}

// These put the picture on a model, as a texture
void Camera::GetProjectionTexMtx(math::MTX34* mtx) const {
    if (mtx != NULL && IsValid()) {
        const CameraData& data = ref();
        if (data.flags & CameraData::FLAG_ORTHO) {
            C_MTXLightOrtho(*mtx, data.top, data.bottom, data.left, data.right, data.lightScaleS, -data.lightScaleT,
                            data.lightTransS, data.lightTransT);
        } else if (data.flags & CameraData::FLAG_FRUSTUM) {
            C_MTXLightFrustum(*mtx, data.top, data.bottom, data.left, data.right, data.near, data.lightScaleS,
                              -data.lightScaleT, data.lightTransS, data.lightTransT);
        } else {
            C_MTXLightPerspective(*mtx, data.fovY, data.aspect, data.lightScaleS, -data.lightScaleT, data.lightTransS,
                                  data.lightTransT);
        }
    }
}

void Camera::GetEnvironmentTexMtx(math::MTX34* mtx) const {
    if (mtx != NULL && IsValid()) {
        const CameraData& data = ref();
        math::MTX34Identity(mtx);
        mtx->m[0][0] = data.lightScaleS;
        mtx->m[0][3] = data.lightTransS;
        mtx->m[1][1] = -data.lightScaleT;
        mtx->m[1][3] = data.lightTransT;
        mtx->m[2][2] = 0.0f;
        mtx->m[2][3] = 1.0f;
    }
}

void Camera::GXSetViewport() const {
    if (!IsValid()) {
        return;
    }
    const CameraData& data = ref();
    const GXRenderModeObj* mode = G3DState::GetRenderModeObj();
    if (mode->field_rendering) {
        ::GXSetViewportJitter(data.viewportOrigin.x, data.viewportOrigin.y, data.viewportSize.x, data.viewportSize.y,
                              data.viewportNear, data.viewportFar, data.flags & CameraData::FLAG_ODD_FIELD ? 1 : 0);
    } else {
        ::GXSetViewport(data.viewportOrigin.x, data.viewportOrigin.y, data.viewportSize.x, data.viewportSize.y,
                        data.viewportNear, data.viewportFar);
    }
}

void Camera::GXSetProjection() const {
    if (!IsValid()) {
        return;
    }
    const CameraData& data = ref();
    if (!(data.flags & CameraData::FLAG_PROJECTION_READY)) {
        UpdateProjectionMtx();
    }
    ::GXSetProjection(data.projectionMtx, data.projection);
}

void Camera::GXSetScissor() const {
    if (!IsValid()) {
        return;
    }
    const CameraData& data = ref();
    ::GXSetScissor(data.scissorX, data.scissorY, data.scissorWidth, data.scissorHeight);
}

void Camera::GXSetScissorBoxOffset() const {
    if (!IsValid()) {
        return;
    }
    const CameraData& data = ref();
    ::GXSetScissorBoxOffset(data.scissorOffsetX, data.scissorOffsetY);
}

void Camera::UpdateCameraMtx() const {
    CameraData& data = const_cast<CameraData&>(ref());
    if (data.flags & CameraData::FLAG_LOOKAT) {
        C_MTXLookAt(data.cameraMtx, data.position, data.up, data.target);
    } else if (data.flags & CameraData::FLAG_AIM) {
        math::MTX34& mtx = data.cameraMtx;
        math::VEC3& position = data.position;
        math::VEC3& target = data.target;
        math::VEC3 back(position.x - target.x, position.y - target.y, position.z - target.z);
        if (back.x == 0.0f && back.z == 0.0f) {
            // Straight down or up
            mtx.m[0][0] = 1.0f;
            mtx.m[0][1] = 0.0f;
            mtx.m[0][2] = 0.0f;
            mtx.m[0][3] = -position.x;
            mtx.m[1][0] = 0.0f;
            mtx.m[1][1] = 0.0f;
            mtx.m[2][0] = 0.0f;
            mtx.m[2][2] = 0.0f;
            if (back.y <= 0.0f) {
                mtx.m[1][2] = 1.0f;
                mtx.m[1][3] = -position.z;
                mtx.m[2][1] = -1.0f;
                mtx.m[2][3] = position.y;
            } else {
                mtx.m[1][2] = -1.0f;
                mtx.m[1][3] = position.z;
                mtx.m[2][1] = 1.0f;
                mtx.m[2][3] = -position.y;
            }
        } else {
            math::VEC3 side(back.z, 0.0f, -back.x);
            math::VEC3 top;
            math::VEC3Normalize(&back, &back);
            math::VEC3Normalize(&side, &side);
            math::VEC3Cross(&top, &back, &side);

            float sin, cos;
            math::SinCosDeg(&sin, &cos, data.twist);
            math::VEC3 right, up;
            right.x = sin * top.x + cos * side.x;
            right.y = sin * top.y;
            right.z = sin * top.z + cos * side.z;
            up.x = cos * top.x - sin * side.x;
            up.y = cos * top.y;
            up.z = cos * top.z - sin * side.z;

            mtx.m[0][0] = right.x;
            mtx.m[0][1] = right.y;
            mtx.m[0][2] = right.z;
            mtx.m[0][3] = -math::VEC3Dot(&position, &right);
            mtx.m[1][0] = up.x;
            mtx.m[1][1] = up.y;
            mtx.m[1][2] = up.z;
            mtx.m[1][3] = -math::VEC3Dot(&position, &up);
            mtx.m[2][0] = back.x;
            mtx.m[2][1] = back.y;
            mtx.m[2][2] = back.z;
            mtx.m[2][3] = -math::VEC3Dot(&position, &back);
        }
    } else {
        math::MTX34& mtx = data.cameraMtx;
        math::VEC3& position = data.position;
        float sinX, sinY, sinZ, cosX, cosY, cosZ;
        math::SinCosDeg(&sinX, &cosX, data.rotation.x);
        math::SinCosDeg(&sinY, &cosY, data.rotation.y);
        math::SinCosDeg(&sinZ, &cosZ, data.rotation.z);

        math::VEC3 right, up, back;
        right.x = sinX * sinY * sinZ + cosY * cosZ;
        right.y = cosX * sinZ;
        right.z = sinX * cosY * sinZ - sinY * cosZ;
        up.x = sinX * sinY * cosZ - cosY * sinZ;
        up.y = cosX * cosZ;
        up.z = sinX * cosY * cosZ + sinY * sinZ;
        back.x = cosX * sinY;
        back.y = -sinX;
        back.z = cosX * cosY;

        mtx.m[0][0] = right.x;
        mtx.m[0][1] = right.y;
        mtx.m[0][2] = right.z;
        mtx.m[0][3] = -math::VEC3Dot(&position, &right);
        mtx.m[1][0] = up.x;
        mtx.m[1][1] = up.y;
        mtx.m[1][2] = up.z;
        mtx.m[1][3] = -math::VEC3Dot(&position, &up);
        mtx.m[2][0] = back.x;
        mtx.m[2][1] = back.y;
        mtx.m[2][2] = back.z;
        mtx.m[2][3] = -math::VEC3Dot(&position, &back);
    }
    data.flags |= CameraData::FLAG_CAMERA_READY;
}

void Camera::UpdateProjectionMtx() const {
    CameraData& data = const_cast<CameraData&>(ref());
    if (data.flags & CameraData::FLAG_ORTHO) {
        C_MTXOrtho(data.projectionMtx, data.top, data.bottom, data.left, data.right, data.near, data.far);
    } else if (data.flags & CameraData::FLAG_FRUSTUM) {
        C_MTXFrustum(data.projectionMtx, data.top, data.bottom, data.left, data.right, data.near, data.far);
    } else {
        C_MTXPerspective(data.projectionMtx, data.fovY, data.aspect, data.near, data.far);
    }
    data.flags |= CameraData::FLAG_PROJECTION_READY;
}

} // namespace g3d
} // namespace nw4r
