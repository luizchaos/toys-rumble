#include "nw4r/g3d_draw.h"
#include "nw4r/g3d_gpu.h"

#include <algorithm>
#include <iterator>
#include <string.h>

namespace nw4r {
namespace g3d {
namespace detail {
namespace ScnDependentMtxFunc {

void EnvironmentMapping(math::MTX34* matrix, s8 camera, s8 light) {
    if (matrix == NULL) {
        return;
    }
    if (camera >= 0 && camera < G3DState::CAMERA_COUNT) {
        math::MTX34Mult(matrix, G3DState::GetCameraMtxPtr(camera), G3DState::GetInvCameraMtxPtr());
        matrix->m[0][3] = matrix->m[1][3] = matrix->m[2][3] = 0.0f;
        math::MTX34Mult(matrix, G3DState::GetEnvironmentTexMtxPtr(), matrix);
        return;
    }
    if (light >= 0 && light < G3DState::LIGHT_COUNT && G3DState::GetLightObj(light)->IsEnable()) {
        math::VEC3 look, cameraUp, right, up;
        const LightObj* object = G3DState::GetLightObj(light);
        object->GetLightDir(&look);
        const math::MTX34* inverseCamera = G3DState::GetInvCameraMtxPtr();
        if (object->IsDiffuseLight() || (look.x == 0.0f && look.y == 0.0f && look.z == 0.0f)) {
            object->GetLightPos(&look);
            math::VEC3TransformNormal(&look, inverseCamera, &look);
            look = -look;
            if (look.x == 0.0f && look.y == 0.0f && look.z == 0.0f) {
                look.y = -1.0f;
            }
        } else {
            math::VEC3TransformNormal(&look, inverseCamera, &look);
        }
        math::VEC3Normalize(&look, &look);
        if (math::FAbs(look.x) < 0.000001f && math::FAbs(look.z) < 0.000001f) {
            cameraUp.x = cameraUp.y = 0.0f;
            if (look.y <= 0.0f) {
                cameraUp.z = -1.0f;
            } else {
                cameraUp.z = 1.0f;
            }
        } else {
            cameraUp.x = cameraUp.z = 0.0f;
            cameraUp.y = 1.0f;
        }
        math::VEC3Cross(&right, &look, &cameraUp);
        math::VEC3Normalize(&right, &right);
        math::VEC3Cross(&up, &right, &look);

        matrix->m[0][0] = right.x;
        matrix->m[0][1] = right.y;
        matrix->m[0][2] = right.z;
        matrix->m[1][0] = up.x;
        matrix->m[1][1] = up.y;
        matrix->m[1][2] = up.z;
        matrix->m[2][0] = -look.x;
        matrix->m[2][1] = -look.y;
        matrix->m[2][2] = -look.z;
        math::MTX34Mult(matrix, matrix, inverseCamera);
        matrix->m[0][3] = matrix->m[1][3] = matrix->m[2][3] = 0.0f;
        // From -1..1 to 0..1, upside down
        static const math::_MTX34 TO_TEXTURE = {
            0.5f, 0.0f, 0.0f, 0.5f, 0.0f, -0.5f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 1.0f,
        };
        math::MTX34Mult(matrix, static_cast<const math::MTX34*>(&TO_TEXTURE), matrix);
        return;
    }
    math::MTX34Copy(matrix, G3DState::GetEnvironmentTexMtxPtr());
}

void ProjectionMapping(math::MTX34* matrix, s8 camera, s8 light) {
    if (matrix == NULL) {
        return;
    }
    if (camera >= 0 && camera < G3DState::CAMERA_COUNT) {
        math::MTX34Mult(matrix, G3DState::GetCameraMtxPtr(camera), G3DState::GetInvCameraMtxPtr());
        math::MTX34Mult(matrix, G3DState::GetProjectionTexMtxPtr(camera), matrix);
    } else {
        math::MTX34Copy(matrix, G3DState::GetProjectionTexMtxPtr());
    }
}

void EnvironmentSpecularMapping(math::MTX34* matrix, s8 camera, s8 light) {
    if (matrix == NULL) {
        return;
    }
    math::VEC3 look, cameraUp, cameraLook;
    const math::MTX34* cameraMatrix = G3DState::GetCameraMtxPtr();
    cameraLook.x = -cameraMatrix->m[2][0];
    cameraLook.y = -cameraMatrix->m[2][1];
    cameraLook.z = -cameraMatrix->m[2][2];
    const math::MTX34* inverseCamera = G3DState::GetInvCameraMtxPtr();
    if (light >= 0 && light < G3DState::LIGHT_COUNT && G3DState::GetLightObj(light)->IsEnable()) {
        math::VEC3 lightLook;
        const LightObj* object = G3DState::GetLightObj(light);
        object->GetLightDir(&lightLook);
        if (object->IsDiffuseLight() || (lightLook.x == 0.0f && lightLook.y == 0.0f && lightLook.z == 0.0f)) {
            object->GetLightPos(&lightLook);
            math::VEC3TransformNormal(&lightLook, inverseCamera, &lightLook);
            lightLook = -lightLook;
            if (lightLook.x == 0.0f && lightLook.y == 0.0f && lightLook.z == 0.0f) {
                lightLook.y = -1.0f;
            }
        } else {
            math::VEC3TransformNormal(&lightLook, inverseCamera, &lightLook);
        }
        if (!object->IsSpecularLight()) {
            C_VECHalfAngle(cameraLook, lightLook, look);
        } else {
            look = -lightLook;
        }
        if (math::FAbs(look.x) < 0.000001f && math::FAbs(look.z) < 0.000001f) {
            cameraUp.x = cameraUp.y = 0.0f;
            if (look.y <= 0.0f) {
                cameraUp.z = -1.0f;
            } else {
                cameraUp.z = 1.0f;
            }
        } else {
            cameraUp.x = cameraUp.z = 0.0f;
            cameraUp.y = 1.0f;
        }
    } else if (camera >= 0 && camera < G3DState::CAMERA_COUNT) {
        const math::MTX34* lightCamera = G3DState::GetCameraMtxPtr(camera);
        cameraUp.x = lightCamera->m[1][0];
        cameraUp.y = lightCamera->m[1][1];
        cameraUp.z = lightCamera->m[1][2];
        math::VEC3 lightLook(-lightCamera->m[2][0], -lightCamera->m[2][1], -lightCamera->m[2][2]);
        C_VECHalfAngle(cameraLook, lightLook, look);
    } else {
        math::MTX34Copy(matrix, G3DState::GetEnvironmentTexMtxPtr());
        return;
    }
    math::VEC3Normalize(&look, &look);
    math::VEC3 right, up;
    math::VEC3Cross(&right, &cameraUp, &look);
    math::VEC3Normalize(&right, &right);
    math::VEC3Cross(&up, &look, &right);

    matrix->m[0][0] = right.x;
    matrix->m[0][1] = right.y;
    matrix->m[0][2] = right.z;
    matrix->m[1][0] = up.x;
    matrix->m[1][1] = up.y;
    matrix->m[1][2] = up.z;
    matrix->m[2][0] = look.x;
    matrix->m[2][1] = look.y;
    matrix->m[2][2] = look.z;
    math::MTX34Mult(matrix, matrix, inverseCamera);
    matrix->m[0][3] = matrix->m[1][3] = matrix->m[2][3] = 0.0f;
    math::MTX34Mult(matrix, G3DState::GetEnvironmentTexMtxPtr(), matrix);
}

void DefaultMapping(math::MTX34* matrix, s8 camera, s8 light) {
    if (matrix == NULL) {
        return;
    }
    math::MTX34Identity(matrix);
}

} // namespace ScnDependentMtxFunc
} // namespace detail

namespace G3DState {
namespace {

enum {
    LIGHTS_IN_SET = LightSetData::MAX_LIGHTS,
};

inline bool IsEqualTexObj(const GXTexObj& a, const GXTexObj& b) {
    return a.opaque[0] == b.opaque[0] && a.opaque[1] == b.opaque[1] && a.opaque[2] == b.opaque[2] &&
           a.opaque[3] == b.opaque[3] && a.opaque[4] == b.opaque[4] && a.opaque[5] == b.opaque[5] &&
           a.opaque[6] == b.opaque[6] && a.opaque[7] == b.opaque[7];
}

inline bool IsEqualTlutObj(const GXTlutObj& a, const GXTlutObj& b) {
    return a.opaque[0] == b.opaque[0] && a.opaque[1] == b.opaque[1] && a.opaque[2] == b.opaque[2];
}

} // namespace

IndTexMtxInfo::IndTexMtxInfo(const ResMatIndMtxAndScale source) : flags(0) {
    if (source.GXGetIndTexMtx(GX_ITM_0, &matrices[0])) {
        flags |= 1 << 0;
    }
    if (source.GXGetIndTexMtx(GX_ITM_1, &matrices[1])) {
        flags |= 1 << 1;
    }
    if (source.GXGetIndTexMtx(GX_ITM_2, &matrices[2])) {
        flags |= 1 << 2;
    }
}

void IndTexMtxInfo::FifoSend() const {
    if (flags & (1 << 0)) {
        fifo::GDSetIndTexMtx(GX_PNMTX0, matrices[0]);
    }
    if (flags & (1 << 1)) {
        fifo::GDSetIndTexMtx(GX_PNMTX1, matrices[1]);
    }
    if (flags & (1 << 2)) {
        fifo::GDSetIndTexMtx(GX_PNMTX2, matrices[2]);
    }
}

void IndTexMtxInfo::SetMtx(GXIndTexMtxID id, const math::MTX34& matrix) {
    if (id == GX_ITM_0) {
        matrices[0] = matrix;
        flags |= 1 << 0;
    } else if (id == GX_ITM_1) {
        matrices[1] = matrix;
        flags |= 1 << 1;
    } else if (id == GX_ITM_2) {
        matrices[2] = matrix;
        flags |= 1 << 2;
    }
}

namespace {

// Whether GX has commands of its own to send before the next display list
class SyncGX {
public:
    SyncGX() : isNeeded_(true) {}

    void Set();
    void Unset() { isNeeded_ = false; }
    bool Get() {
        bool isNeeded = isNeeded_;
        Unset();
        return isNeeded;
    }
    void Invalidate() { isNeeded_ = true; }

private:
    bool isNeeded_;
};

SyncGX sSync;

void SyncGX::Set() {
    isNeeded_ = true;
}

// The number of things that the processor makes for each vertex and pixel
class GenMode2 {
public:
    GenMode2()
        : texGenCount_(1), channelCount_(0), tevStageCount_(1), indirectStageCount_(0), cullMode_(GX_CULL_BACK),
          flags_(0) {}

    void Invalidate() {
        texGenCount_ = 1;
        channelCount_ = 0;
        tevStageCount_ = 1;
        indirectStageCount_ = 0;
        cullMode_ = GX_CULL_BACK;
        flags_ = 0;
    }
    void LoadBP() {
        if ((flags_ & FLAG_SET) && (flags_ & FLAG_ALL_LOADED) == FLAG_XF_LOADED) {
            fifo::GDSetGenMode2Ex_BP(texGenCount_, channelCount_, tevStageCount_, indirectStageCount_, cullMode_);
            flags_ |= FLAG_BP_LOADED;
        }
    }
    void LoadXF() {
        if ((flags_ & FLAG_SET) && (flags_ & FLAG_ALL_LOADED) != FLAG_ALL_LOADED) {
            fifo::GDSetGenMode2(texGenCount_, channelCount_, tevStageCount_, indirectStageCount_, cullMode_);
            flags_ |= FLAG_BP_LOADED | FLAG_XF_LOADED;
        }
    }
    void SetResGenMode(const ResGenMode mode) {
        if (texGenCount_ != mode.GXGetNumTexGens()) {
            texGenCount_ = mode.GXGetNumTexGens();
            flags_ &= ~FLAG_ALL_LOADED;
        }
        if (channelCount_ != mode.GXGetNumChans()) {
            channelCount_ = mode.GXGetNumChans();
            flags_ &= ~FLAG_ALL_LOADED;
        }
        if (tevStageCount_ != mode.GXGetNumTevStages()) {
            tevStageCount_ = mode.GXGetNumTevStages();
            flags_ &= ~FLAG_BP_LOADED;
        }
        if (indirectStageCount_ != mode.GXGetNumIndStages()) {
            indirectStageCount_ = mode.GXGetNumIndStages();
            flags_ &= ~FLAG_BP_LOADED;
        }
        if (cullMode_ != mode.GXGetCullMode()) {
            cullMode_ = mode.GXGetCullMode();
            flags_ &= ~FLAG_BP_LOADED;
        }
        if (!(flags_ & FLAG_SET)) {
            flags_ &= ~FLAG_ALL_LOADED;
            flags_ |= FLAG_SET;
        }
    }
    u8 GXGetNumTexGens() const { return texGenCount_; }
    u8 GXGetNumChans() const { return channelCount_; }
    u8 GXGetNumIndStages() const { return indirectStageCount_; }

private:
    enum {
        FLAG_BP_LOADED = 1 << 0,
        FLAG_XF_LOADED = 1 << 1,
        FLAG_SET = 1 << 2,

        FLAG_ALL_LOADED = FLAG_BP_LOADED | FLAG_XF_LOADED,
    };

    u8 texGenCount_;
    u8 channelCount_;
    u8 tevStageCount_;
    u8 indirectStageCount_;
    GXCullMode cullMode_;
    u32 flags_;
};

GenMode2 sGenMode;

struct TexMapSize {
    u16 width;
    u16 height;
};

struct TexCoordScale {
    u16 width;
    u16 height;
    u32 unused;
};

// The texture coordinates need the size of the texture that they use
class TexCoordScaleState {
public:
    TexCoordScaleState() { memset(this, 0, sizeof(TexCoordScaleState)); }

    void Invalidate() { flags_ = 0; }
    void UpdateTexMapSize(GXTexMapID map, u16 width, u16 height) {
        sizes_[map].width = width;
        sizes_[map].height = height;
        flags_ |= FLAG_MAPS;
        flags_ &= ~FLAG_LOADED;
    }
    void UpdateTable(const ResTev tev) {
        const u32* maps = reinterpret_cast<const u32*>(tev.ref().maps);
        if (!(flags_ & FLAG_MAPS) || maps[0] != mapWords_[0] || maps[1] != mapWords_[1]) {
            mapWords_[0] = maps[0];
            mapWords_[1] = maps[1];
            flags_ |= FLAG_MAPS;
            flags_ &= ~FLAG_LOADED;
        }
    }
    void LoadTexCoordScale(u8 count) {
        if ((flags_ & FLAG_MAPS) && !(flags_ & FLAG_LOADED) && count != 0) {
            LoadTexCoordScale_(count);
        }
    }

private:
    enum {
        FLAG_LOADED = 1 << 0,
        FLAG_MAPS = 1 << 1,
    };

    void LoadTexCoordScale_(u8 count);

    u32 flags_;
    TexMapSize sizes_[GX_MAX_TEXMAP];
    TexCoordScale scales_[GX_MAX_TEXCOORD];
    union {
        u8 maps_[GX_MAX_TEXCOORD];
        u32 mapWords_[GX_MAX_TEXCOORD / sizeof(u32)];
    };
};

TexCoordScaleState sTexCoordScale;

void TexCoordScaleState::LoadTexCoordScale_(u8 count) {
    for (u8 i = 0; i < count; i++) {
        if (maps_[i] == GX_TEXMAP_NULL) {
            continue;
        }
        scales_[i].width = sizes_[maps_[i]].width;
        scales_[i].height = sizes_[maps_[i]].height;
        fifo::GDSetTexCoordScale2(static_cast<GXTexCoordID>(i), scales_[i].width, false, false, scales_[i].height,
                                  false, false);
    }
    flags_ |= FLAG_LOADED;
}

class TexState {
public:
    TexState() : validMaps_(0) {}

    void Invalidate() { validMaps_ = 0; }
    void Invalidate(GXTexMapID map) { validMaps_ &= ~(1 << map); }
    void LoadResTexObj(const ResTexObj textures) {
        for (u32 i = 0; i < GX_MAX_TEXMAP; i++) {
            if (!textures.IsValidTexObj(static_cast<GXTexMapID>(i))) {
                continue;
            }
            GXTexMapID id = static_cast<GXTexMapID>(i);
            const GXTexObj* texture = textures.GetTexObj(id);
            u8 mask = 1 << id;
            if (!(validMaps_ & mask) || !IsEqualTexObj(*texture, textures_[id])) {
                validMaps_ |= mask;
                textures_[id] = *texture;
                GXLoadTexObj(texture, id);
                sTexCoordScale.UpdateTexMapSize(id, GXGetTexObjWidth(texture), GXGetTexObjHeight(texture));
            }
        }
    }

private:
    GXTexObj textures_[GX_MAX_TEXMAP];
    u8 validMaps_;
};

TexState sTextures __attribute__((aligned(32)));

class TlutState {
public:
    TlutState() : validTluts_(0) {}

    void Invalidate() { validTluts_ = 0; }
    void LoadResTlutObj(const ResTlutObj palettes) {
        for (u32 i = 0; i < 8; i++) {
            if (!palettes.IsValidTlut(static_cast<GXTlut>(i))) {
                continue;
            }
            GXTlut id = static_cast<GXTlut>(i);
            const GXTlutObj* palette = palettes.GetTlut(id);
            u16 mask = 1 << id;
            if (!(validTluts_ & mask) || !IsEqualTlutObj(*palette, palettes_[id])) {
                validTluts_ |= mask;
                palettes_[id] = *palette;
                GXLoadTlut(const_cast<GXTlutObj*>(palette), id);
                sTextures.Invalidate(static_cast<GXTexMapID>(id));
            }
        }
    }

private:
    GXTlutObj palettes_[8];
    u16 validTluts_;
};

TlutState sPalettes __attribute__((aligned(32)));

class ShpState {
public:
    ShpState() { cache_.Clear(); }

    void Invalidate() { cache_.Clear(); }
    bool IsCacheEqual(const ResCacheVtxDescv& other) {
        if (other == cache_) {
            return true;
        }
        cache_ = other;
        return false;
    }

private:
    ResCacheVtxDescv cache_;
};

ShpState sShape;

class CurrMtxState {
public:
    CurrMtxState() : isLoaded_(false) {}

    void Invalidate() { isLoaded_ = false; }
    void SetCurrMtx() {
        if (isLoaded_) {
            return;
        }
        fifo::GDResetCurrentMtx();
        isLoaded_ = true;
    }

private:
    bool isLoaded_;
};

CurrMtxState sCurrentMatrix;

// The matrices of the textures that do nothing now
class PostTexMtxState {
public:
    PostTexMtxState() : identities_(0) {}

    void Invalidate() { identities_ = 0; }
    bool IsIdentity(u32 id) const { return identities_ & (1 << id); }
    void SetIdentity(u32 id) { identities_ |= (1 << id); }
    void ResetIdentity(u32 id) { identities_ &= ~(1 << id); }

private:
    u32 identities_;
};

PostTexMtxState sPostTextureMatrices;

class PreTexMtxState {
public:
    PreTexMtxState() { Invalidate(); }

    void Invalidate() {
        types_[0] = types_[1] = types_[2] = types_[3] = types_[4] = types_[5] = types_[6] = types_[7] =
            SCNDEPENDENT_TEXMTX_FUNCTYPE_TEXMTX_NOT_EXIST;
    }
    void SetFuncType(u32 id, ScnDependentTexMtxFuncType type) { types_[id] = type; }
    // `id` is the one of the matrix of the node
    void SetCurrentMtx(int id) const {
        bool isAllIdentity = true;
        u32 matrices[MATRIX_COUNT];
        if (id < 0) {
            return;
        }
        for (u32 i = 0; i < MATRIX_COUNT; i++) {
            if (types_[i] == SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_NRM) {
                matrices[i] = i * 3 + GX_TEXMTX0;
                fifo::GDLoadTexMtxImm3x3(*GetViewNrmMtxPtr(static_cast<u16>(id)), matrices[i]);
                isAllIdentity = false;
            } else if (types_[i] == SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_POS) {
                matrices[i] = GX_PNMTX0;
                isAllIdentity = false;
            } else {
                matrices[i] = GX_IDENTITY;
            }
        }
        if (isAllIdentity) {
            sCurrentMatrix.SetCurrMtx();
        } else {
            fifo::GDSetCurrentMtx(matrices);
            sCurrentMatrix.Invalidate();
        }
    }

private:
    enum {
        MATRIX_COUNT = 8,
    };

    ScnDependentTexMtxFuncType types_[MATRIX_COUNT];
};

PreTexMtxState sPreTextureMatrices;

class TevState {
public:
    TevState() : tev_(NULL) {}

    void Invalidate() { tev_ = NULL; }
    bool IsTevEqual(const ResTev tev) {
        if (tev.ptr() == tev_) {
            return true;
        }
        tev_ = tev.ptr();
        return false;
    }

private:
    const ResTevData* tev_;
};

TevState sTev;

// The matrices of all the nodes of the model, seen from the camera
class PosNrmMtxArrayState {
public:
    PosNrmMtxArrayState() : positions_(NULL), normals_(NULL), textures_(NULL) {}

    void Invalidate() {
        positions_ = NULL;
        normals_ = NULL;
        textures_ = NULL;
    }
    void SetViewPosNrmMtxArray(const math::MTX34* positions, const math::MTX33* normals,
                               const math::MTX34* textures) {
        positions_ = positions;
        normals_ = normals;
        textures_ = textures;
        if (positions_ != NULL) {
            GXSetArray(GX_POS_MTX_ARRAY, positions_, sizeof(math::MTX34));
        }
        if (normals_ != NULL) {
            GXSetArray(GX_NRM_MTX_ARRAY, normals_, sizeof(math::MTX33));
        }
        if (textures_ != NULL) {
            GXSetArray(GX_TEX_MTX_ARRAY, textures_, sizeof(math::MTX34));
        }
    }
    const math::MTX34* GetViewPosMtxPtr(u32 id) const {
        if (positions_ != NULL) {
            return &positions_[id];
        }
        return NULL;
    }
    const math::MTX33* GetViewNrmMtxPtr(u32 id) const {
        if (normals_ != NULL) {
            return &normals_[id];
        }
        static math::MTX33 matrix;
        detail::CalcViewNrmMtx(&matrix, GetViewPosMtxPtr(id));
        return &matrix;
    }

private:
    const math::MTX34* positions_;
    const math::MTX33* normals_;
    const math::MTX34* textures_;
};

PosNrmMtxArrayState sNodeMatrices;

// The functions for the textures that depend on the scene. The first five are always the same.
class ScnDependentTexMtxFuncTable {
public:
    ScnDependentTexMtxFuncTable() {
        entries_[0].function = detail::ScnDependentMtxFunc::DefaultMapping;
        entries_[0].type = SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_TEXCOORD;
        entries_[1].function = detail::ScnDependentMtxFunc::EnvironmentMapping;
        entries_[1].type = SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_NRM;
        entries_[2].function = detail::ScnDependentMtxFunc::ProjectionMapping;
        entries_[2].type = SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_POS;
        entries_[3].function = detail::ScnDependentMtxFunc::EnvironmentMapping;
        entries_[3].type = SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_NRM;
        entries_[4].function = detail::ScnDependentMtxFunc::EnvironmentSpecularMapping;
        entries_[4].type = SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_NRM;
        for (u32 i = 5; i < TEXTURE_MATRIX_FUNCTION_COUNT; i++) {
            entries_[i].function = detail::ScnDependentMtxFunc::DefaultMapping;
            entries_[i].type = SCNDEPENDENT_TEXMTX_FUNCTYPE_SRC_TEXCOORD;
        }
    }

    ScnDependentTexMtxFuncType GetFuncType(u32 id) {
        if (id >= TEXTURE_MATRIX_FUNCTION_COUNT) {
            id = 0;
        }
        return entries_[id].type;
    }
    void Calc(u32 id, math::MTX34* matrix, s8 camera, s8 light) {
        if (id >= TEXTURE_MATRIX_FUNCTION_COUNT) {
            id = 0;
        }
        if (camera >= CAMERA_COUNT) {
            camera = -1;
        }
        if (light >= LIGHT_COUNT) {
            light = -1;
        }
        entries_[id].function(matrix, camera, light);
    }

private:
    struct {
        ScnDependentTexMtxFuncPtr function;
        ScnDependentTexMtxFuncType type;
    } entries_[TEXTURE_MATRIX_FUNCTION_COUNT];
};

ScnDependentTexMtxFuncTable sTextureMatrixFunctions;

class FogState {
public:
    FogState() : flags_(0), current_(-1) {
        for (u32 i = 0; i < FOG_COUNT; i++) {
            Fog(&fogs_[i]).Init();
        }
    }

    void Invalidate() { flags_ = 0; }
    void SetFog(const Fog fog, int index) {
        if (index < 0 || index >= FOG_COUNT || !fog.IsValid()) {
            return;
        }
        if (current_ == index) {
            if (memcmp(&fog.ref(), &fogs_[index], sizeof(FogData)) == 0) {
                return;
            }
            Invalidate();
        }
        fog.CopyTo(&fogs_[index]);
    }
    void LoadFog(int index) {
        if (!(flags_ & FLAG_0) || !(flags_ & FLAG_1) || index != current_) {
            if (index < 0 || index >= FOG_COUNT) {
                GXColor color = {0, 0, 0, 0};
                GXSetFog(GX_FOG_NONE, 0.0f, 0.0f, 0.0f, 0.0f, color);
            } else {
                Fog(&fogs_[index]).SetGP();
            }
            flags_ |= FLAG_0 | FLAG_1;
            current_ = index;
        }
    }

private:
    enum {
        FLAG_0 = 1 << 0,
        FLAG_1 = 1 << 1,
    };

    u32 flags_;
    int current_;
    FogData fogs_[FOG_COUNT];
};

FogState sFogs;

// The processor has eight lights, for the 128 of the scene
class LightState {
public:
    LightState();

    void Invalidate();
    void SetLightSetting(const LightSetting& setting);
    const LightObj* GetLightObj(int index) const;
    void LoadLightSet(int index, u32* diffuseColorLights, u32* diffuseAlphaLights, u32* specularColorLights,
                      u32* specularAlphaLights, AmbLightObj* ambient);

private:
    LightSetting setting_;
    int currentSet_;
    u32 diffuseColorLights_;
    u32 diffuseAlphaLights_;
    u32 specularColorLights_;
    u32 specularAlphaLights_;
    s8 loadedLights_[LIGHTS_IN_SET];
    LightObj lights_[LIGHT_COUNT];
    AmbLightObj ambientLights_[LIGHT_COUNT];
    LightSetData sets_[LIGHT_SET_COUNT];
};

LightState sLights;

LightState::LightState() : setting_(lights_, ambientLights_, LIGHT_COUNT, sets_, LIGHT_SET_COUNT) {
    Invalidate();
}

void LightState::Invalidate() {
    currentSet_ = -1;
    diffuseColorLights_ = 0;
    diffuseAlphaLights_ = 0;
    specularColorLights_ = 0;
    specularAlphaLights_ = 0;
    loadedLights_[0] = loadedLights_[1] = loadedLights_[2] = loadedLights_[3] = loadedLights_[4] = loadedLights_[5] =
        loadedLights_[6] = loadedLights_[7] = -1;
}

void LightState::SetLightSetting(const LightSetting& setting) {
    setting_.Import(setting);
    const math::MTX34* camera = GetCameraMtxPtr();
    setting_.ApplyViewMtx(*camera, setting.GetNumLightObj());
    Invalidate();
    u32 lightCount = setting_.GetNumLightObj();
    u32 i = 0;
    u32 index = 0;
    for (; i < LIGHTS_IN_SET && index < lightCount; index++) {
        const LightObj& light = setting_.GetLightObjArray()[index];
        if (!light.IsEnable()) {
            continue;
        }
        loadedLights_[i] = index;
        GXLightID id = static_cast<GXLightID>(1 << i);
        GXLoadLightObjImm(light, id);
        i++;
    }
}

const LightObj* LightState::GetLightObj(int index) const {
    if (index >= 0 && index < LIGHT_COUNT) {
        return &lights_[index];
    }
    return NULL;
}

void LightState::LoadLightSet(int index, u32* diffuseColorLights, u32* diffuseAlphaLights, u32* specularColorLights,
                              u32* specularAlphaLights, AmbLightObj* ambient) {
    if (index < 0 || index >= LIGHT_SET_COUNT) {
        if (diffuseColorLights != NULL) {
            *diffuseColorLights = 0;
        }
        if (diffuseAlphaLights != NULL) {
            *diffuseAlphaLights = 0;
        }
        if (specularColorLights != NULL) {
            *specularColorLights = 0;
        }
        if (specularAlphaLights != NULL) {
            *specularAlphaLights = 0;
        }
        if (ambient != NULL) {
            ambient->r = ambient->g = ambient->b = ambient->a = 255;
        }
        return;
    }
    if (ambient != NULL) {
        int ambientLight = sets_[index].ambientLight;
        if (ambientLight < 0) {
            ambient->r = ambient->g = ambient->b = ambient->a = 255;
        } else {
            *ambient = ambientLights_[ambientLight];
        }
    }
    if (currentSet_ == index) {
        if (diffuseColorLights != NULL) {
            *diffuseColorLights = diffuseColorLights_;
        }
        if (diffuseAlphaLights != NULL) {
            *diffuseAlphaLights = diffuseAlphaLights_;
        }
        if (specularColorLights != NULL) {
            *specularColorLights = specularColorLights_;
        }
        if (specularAlphaLights != NULL) {
            *specularAlphaLights = specularAlphaLights_;
        }
        return;
    }

    LightSetData& set = sets_[index];
    diffuseColorLights_ = 0;
    diffuseAlphaLights_ = 0;
    specularColorLights_ = 0;
    specularAlphaLights_ = 0;
    currentSet_ = index;
    for (u32 i = 0; i < LIGHTS_IN_SET; i++) {
        s8 light = set.lights[i];
        if (light < 0) {
            continue;
        }
        if (!lights_[light].IsEnable()) {
            continue;
        }
        s8* loaded = std::find(loadedLights_, loadedLights_ + LIGHTS_IN_SET, light);
        GXLightID id;
        if (loaded == loadedLights_ + LIGHTS_IN_SET) {
            loaded = std::find(loadedLights_, loadedLights_ + LIGHTS_IN_SET, -1);
            if (loaded != loadedLights_ + LIGHTS_IN_SET) {
                id = static_cast<GXLightID>(1 << std::distance(loadedLights_, loaded));
                GXLoadLightObjImm(lights_[light], id);
                *loaded = light;
            } else {
                // In place of a light that this set does not use
                u32 j;
                for (j = 0; j < LIGHTS_IN_SET; j++) {
                    s8* used = std::find(set.lights, set.lights + LIGHTS_IN_SET, loadedLights_[j]);
                    if (used == set.lights + LIGHTS_IN_SET) {
                        break;
                    }
                }
                id = static_cast<GXLightID>(1 << j);
                GXLoadLightObjImm(lights_[light], id);
                loadedLights_[j] = light;
            }
        } else {
            id = static_cast<GXLightID>(1 << std::distance(loadedLights_, loaded));
        }
        if (lights_[light].IsSpecularLight()) {
            if (lights_[light].IsColorEnable()) {
                specularColorLights_ |= id;
            }
            if (lights_[light].IsAlphaEnable()) {
                specularAlphaLights_ |= id;
            }
        } else {
            if (lights_[light].IsColorEnable()) {
                diffuseColorLights_ |= id;
            }
            if (lights_[light].IsAlphaEnable()) {
                diffuseAlphaLights_ |= id;
            }
        }
    }
    if (diffuseColorLights != NULL) {
        *diffuseColorLights = diffuseColorLights_;
    }
    if (diffuseAlphaLights != NULL) {
        *diffuseAlphaLights = diffuseAlphaLights_;
    }
    if (specularColorLights != NULL) {
        *specularColorLights = specularColorLights_;
    }
    if (specularAlphaLights != NULL) {
        *specularAlphaLights = specularAlphaLights_;
    }
}

class CameraMtxState {
public:
    CameraMtxState();

    void SetCameraProjMtx(const Camera& camera, int index, bool isCurrent);

    const math::MTX34* GetInvCameraMtxPtr() const {
        if (!(flags_ & FLAG_INVERSE)) {
            math::MTX34Inv(&inverse_, GetCameraMtxPtr());
            flags_ |= FLAG_INVERSE;
        }
        return &inverse_;
    }
    const math::MTX34* GetCameraMtxPtr() const { return &cameras_[current_]; }
    const math::MTX34* GetCameraMtxPtr(int index) const {
        if (index < CAMERA_COUNT && index >= 0) {
            return &cameras_[index];
        }
        return NULL;
    }
    const math::MTX34* GetProjectionTexMtxPtr() const { return &projectionTextures_[current_]; }
    const math::MTX34* GetProjectionTexMtxPtr(int index) const {
        if (index < CAMERA_COUNT && index >= 0) {
            return &projectionTextures_[index];
        }
        return NULL;
    }
    const math::MTX34* GetEnvironmentTexMtxPtr() const { return &environmentTextures_[current_]; }

private:
    enum {
        FLAG_INVERSE = 1 << 0,
    };

    mutable u16 flags_;
    u16 current_;
    mutable math::MTX34 inverse_; // Of the current camera
    math::MTX34 cameras_[CAMERA_COUNT];
    math::MTX44 projections_[CAMERA_COUNT];
    math::MTX34 projectionTextures_[CAMERA_COUNT];
    math::MTX34 environmentTextures_[CAMERA_COUNT];
};

CameraMtxState sCameras;

CameraMtxState::CameraMtxState() : flags_(0), current_(0) {
    math::MTX34Identity(&inverse_);
    for (u32 i = 0; i < CAMERA_COUNT; i++) {
        math::MTX34Identity(&cameras_[i]);
        math::MTX44Identity(&projections_[i]);
        math::MTX34Identity(&projectionTextures_[i]);
        math::MTX34Identity(&environmentTextures_[i]);
    }
}

void CameraMtxState::SetCameraProjMtx(const Camera& camera, int index, bool isCurrent) {
    if (index >= CAMERA_COUNT || index < 0) {
        return;
    }
    camera.GetCameraMtx(&cameras_[index]);
    camera.GetProjectionMtx(&projections_[index]);
    camera.GetProjectionTexMtx(&projectionTextures_[index]);
    camera.GetEnvironmentTexMtx(&environmentTextures_[index]);
    if (isCurrent) {
        current_ = static_cast<u16>(index);
        flags_ &= ~FLAG_INVERSE;
    }
}

GXRenderModeObj sRenderMode;

class Misc {
public:
    Misc() : flags_(0), isDepthFirst_(FALSE) {}

    void Invalidate() { InvalidateZCompLoc(); }
    void InvalidateZCompLoc() { flags_ &= ~FLAG_DEPTH_FIRST; }
    void GXSetZCompLoc(GXBool isDepthFirst) {
        if (!(flags_ & FLAG_DEPTH_FIRST) || isDepthFirst_ != isDepthFirst) {
            flags_ |= FLAG_DEPTH_FIRST;
            isDepthFirst_ = isDepthFirst;
            ::GXSetZCompLoc(isDepthFirst);
            sSync.Set();
        }
    }

private:
    enum {
        FLAG_DEPTH_FIRST = 1 << 0,
    };

    u32 flags_;
    GXBool isDepthFirst_;
};

Misc sMisc;

} // namespace

void LoadResMatMisc(const ResMatMisc misc) {
    if (!misc.IsValid()) {
        return;
    }
    sMisc.GXSetZCompLoc(misc.GXGetZCompLoc());
}

void LoadResTexObj(const ResTexObj textures) {
    if (!textures.IsValid()) {
        return;
    }
    sTextures.LoadResTexObj(textures);
    sSync.Set();
}

void LoadResTlutObj(const ResTlutObj palettes) {
    if (!palettes.IsValid()) {
        return;
    }
    sPalettes.LoadResTlutObj(palettes);
    sSync.Set();
}

void LoadResGenMode(const ResGenMode mode) {
    if (!mode.IsValid()) {
        return;
    }
    sGenMode.SetResGenMode(mode);
}

void LoadResTev(const ResTev tev) {
    if (!tev.IsValid()) {
        return;
    }
    if (sTev.IsTevEqual(tev)) {
        return;
    }
    sGenMode.LoadBP();
    tev.CallDisplayList(sSync.Get());
    sTexCoordScale.UpdateTable(tev);
    sTexCoordScale.LoadTexCoordScale(sGenMode.GXGetNumTexGens());
}

void LoadResMatPix(const ResMatPix pixels) {
    if (!pixels.IsValid()) {
        return;
    }
    sGenMode.LoadBP();
    pixels.CallDisplayList(sSync.Get());
}

void LoadResMatTevColor(const ResMatTevColor colors) {
    if (!colors.IsValid()) {
        return;
    }
    sGenMode.LoadBP();
    colors.CallDisplayList(sSync.Get());
}

void LoadResMatIndMtxAndScale(const ResMatIndMtxAndScale matrices) {
    if (!matrices.IsValid()) {
        return;
    }
    sGenMode.LoadBP();
    matrices.CallDisplayList(sGenMode.GXGetNumIndStages(), sSync.Get());
}

void LoadResMatIndMtxAndScale(const ResMatIndMtxAndScale matrices, IndMtxOp& operation) {
    if (!matrices.IsValid()) {
        return;
    }
    LoadResMatIndMtxAndScale(matrices);
    IndTexMtxInfo info(matrices);
    operation(&info);
    info.FifoSend();
}

void LoadResMatChan(const ResMatChan channels, u32 diffuseColorLights, u32 diffuseAlphaLights, u32 specularColorLights,
                    u32 specularAlphaLights, GXColor ambient, bool isLightOff) {
    if (!channels.IsValid()) {
        return;
    }
    {
        // The first channel has the light of all sides
        const ResChanData::Channel& channel = channels.ref().channels[0];
        if (channel.flags & ResChanData::FLAG_MATERIAL_COLOR) {
            if (channel.flags & ResChanData::FLAG_MATERIAL_ALPHA) {
                fifo::GDSetChanMatColor(GX_COLOR0, channel.materialColor);
            } else {
                fifo::GDSetChanMatColor(GX_COLOR0, channel.materialColor);
            }
        } else if (channel.flags & ResChanData::FLAG_MATERIAL_ALPHA) {
            fifo::GDSetChanMatColor(GX_COLOR0, channel.materialColor);
        }

        GXColor color;
        color.r = 0.5f + (ambient.r * channel.ambientColor.r) * (1.0f / 255.0f);
        color.g = 0.5f + (ambient.g * channel.ambientColor.g) * (1.0f / 255.0f);
        color.b = 0.5f + (ambient.b * channel.ambientColor.b) * (1.0f / 255.0f);
        color.a = 0.5f + (ambient.a * channel.ambientColor.a) * (1.0f / 255.0f);
        if (channel.flags & ResChanData::FLAG_AMBIENT_COLOR) {
            if (channel.flags & ResChanData::FLAG_AMBIENT_ALPHA) {
                fifo::GDSetChanAmbColor(GX_COLOR0, color);
            } else {
                fifo::GDSetChanAmbColor(GX_COLOR0, color);
            }
        } else if (channel.flags & ResChanData::FLAG_AMBIENT_ALPHA) {
            fifo::GDSetChanAmbColor(GX_COLOR0, color);
        }

        if (isLightOff) {
            if (channel.flags & ResChanData::FLAG_CONTROL_COLOR) {
                fifo::GDSetChanCtrlLightOff(GX_COLOR0, channel.colorControl, diffuseColorLights);
            }
            if (channel.flags & ResChanData::FLAG_CONTROL_ALPHA) {
                fifo::GDSetChanCtrlLightOff(GX_ALPHA0, channel.alphaControl, diffuseAlphaLights);
            }
        } else {
            if (channel.flags & ResChanData::FLAG_CONTROL_COLOR) {
                fifo::GDSetChanCtrl(GX_COLOR0, channel.colorControl, diffuseColorLights);
            }
            if (channel.flags & ResChanData::FLAG_CONTROL_ALPHA) {
                fifo::GDSetChanCtrl(GX_ALPHA0, channel.alphaControl, diffuseAlphaLights);
            }
        }
    }
    {
        if (sGenMode.GXGetNumChans() == 2) {
            const ResChanData::Channel& channel = channels.ref().channels[1];
            if (channel.flags & ResChanData::FLAG_MATERIAL_COLOR) {
                if (channel.flags & ResChanData::FLAG_MATERIAL_ALPHA) {
                    fifo::GDSetChanMatColor(GX_COLOR1, channel.materialColor);
                } else {
                    fifo::GDSetChanMatColor(GX_COLOR1, channel.materialColor);
                }
            } else if (channel.flags & ResChanData::FLAG_MATERIAL_ALPHA) {
                fifo::GDSetChanMatColor(GX_COLOR1, channel.materialColor);
            }

            if (channel.flags & ResChanData::FLAG_AMBIENT_COLOR) {
                if (channel.flags & ResChanData::FLAG_AMBIENT_ALPHA) {
                    fifo::GDSetChanAmbColor(GX_COLOR1, channel.ambientColor);
                } else {
                    fifo::GDSetChanAmbColor(GX_COLOR1, channel.ambientColor);
                }
            } else if (channel.flags & ResChanData::FLAG_AMBIENT_ALPHA) {
                fifo::GDSetChanAmbColor(GX_COLOR1, channel.ambientColor);
            }

            if (isLightOff) {
                if (channel.flags & ResChanData::FLAG_CONTROL_COLOR) {
                    fifo::GDSetChanCtrlLightOff(GX_COLOR1, channel.colorControl, specularColorLights);
                }
                if (channel.flags & ResChanData::FLAG_CONTROL_ALPHA) {
                    fifo::GDSetChanCtrlLightOff(GX_ALPHA1, channel.alphaControl, specularAlphaLights);
                }
            } else {
                if (channel.flags & ResChanData::FLAG_CONTROL_COLOR) {
                    fifo::GDSetChanCtrl(GX_COLOR1, channel.colorControl, specularColorLights);
                }
                if (channel.flags & ResChanData::FLAG_CONTROL_ALPHA) {
                    fifo::GDSetChanCtrl(GX_ALPHA1, channel.alphaControl, specularAlphaLights);
                }
            }
        } else {
            fifo::GDSetChanCtrl(GX_COLOR1, 0, 0);
            fifo::GDSetChanCtrl(GX_ALPHA1, 0, 0);
        }
    }
    sGenMode.LoadXF();
}

void LoadResMatTexCoordGen(const ResMatTexCoordGen generators) {
    if (!generators.IsValid()) {
        return;
    }
    generators.CallDisplayList(sGenMode.GXGetNumTexGens(), sSync.Get());
    sGenMode.LoadXF();
}

void LoadResTexSrt(const ResTexSrt transforms) {
    math::MTX34 matrix;
    for (u32 i = 0; i < ResTexSrtData::TEXTURE_COUNT; i++) {
        if (transforms.IsExist(i)) {
            bool isIdentity = true;
            const TexMtxEffect& effect = transforms.ref().effects[i];
            math::MTX34Identity(&matrix);
            if (effect.mapMode != 0) {
                sTextureMatrixFunctions.Calc(effect.mapMode, &matrix, effect.camera, effect.light);
                sPreTextureMatrices.SetFuncType(i, sTextureMatrixFunctions.GetFuncType(effect.mapMode));
                isIdentity = false;
            } else {
                sPreTextureMatrices.SetFuncType(i, SCNDEPENDENT_TEXMTX_FUNCTYPE_TEXMTX_NOT_EXIST);
            }
            if (!transforms.IsIdentity(i)) {
                if (isIdentity) {
                    if (!(effect.flags & TexMtxEffect::FLAG_IDENTITY)) {
                        isIdentity = false;
                        math::MTX34Copy(&matrix, static_cast<const math::MTX34*>(&effect.transform));
                    }
                } else {
                    math::MTX34Mult(&matrix, static_cast<const math::MTX34*>(&effect.transform), &matrix);
                }
                if (effect.mapMode == 0) {
                    CalcTexMtx(&matrix, isIdentity, transforms.ref().transforms[i], transforms.GetTexSrtFlag(i),
                               transforms.GetTexMtxMode());
                } else {
                    // The result of the function of the scene has the third coordinate
                    math::MTX34 transform;
                    CalcTexMtx(&transform, true, transforms.ref().transforms[i], transforms.GetTexSrtFlag(i),
                               transforms.GetTexMtxMode());
                    std::swap(transform.m[0][2], transform.m[0][3]);
                    std::swap(transform.m[1][2], transform.m[1][3]);
                    math::MTX34Mult(&matrix, &transform, &matrix);
                }
                isIdentity = false;
            }
            if (isIdentity) {
                if (!sPostTextureMatrices.IsIdentity(i)) {
                    math::MTX34 identity;
                    sPostTextureMatrices.SetIdentity(i);
                    math::MTX34Identity(&identity);
                    GXLoadTexMtxImm(identity, i * 3 + GX_PTTEXMTX0, GX_MTX3x4);
                }
            } else {
                sPostTextureMatrices.ResetIdentity(i);
                GXLoadTexMtxImm(matrix, i * 3 + GX_PTTEXMTX0, GX_MTX3x4);
            }
        } else {
            sPreTextureMatrices.SetFuncType(i, SCNDEPENDENT_TEXMTX_FUNCTYPE_TEXMTX_NOT_EXIST);
        }
    }
}

void LoadResShpPrePrimitive(const ResShp shape) {
    if (!shape.IsValid()) {
        return;
    }
    sTexCoordScale.LoadTexCoordScale(sGenMode.GXGetNumTexGens());
    sGenMode.LoadXF();
    shape.CallPrePrimitiveDisplayList(sSync.Get(), sShape.IsCacheEqual(shape.ref().descriptorCache));
}

void LoadResShpPrimitive(const ResShp shape, const math::MTX34* positions, const math::MTX34* normals) {
    if (!shape.IsValid()) {
        return;
    }
    sTexCoordScale.LoadTexCoordScale(sGenMode.GXGetNumTexGens());
    int id = shape.ref().matrixIndex;
    bool isEnvelope = (id & ResShpData::MATRIX_INDEX_ENVELOPE) != 0;
    if (!isEnvelope) {
        if (positions != NULL) {
            GXLoadPosMtxImm(*positions, GX_PNMTX0);
            if (shape.ExistVtxDesc(GX_VA_NRM)) {
                if (normals != NULL) {
                    GXLoadNrmMtxImm(*normals, GX_PNMTX0);
                } else {
                    GXLoadNrmMtxImm(*positions, GX_PNMTX0);
                }
            }
        } else {
            GXLoadPosMtxIndx(id, GX_PNMTX0);
            if (shape.ExistVtxDesc(GX_VA_NRM)) {
                GXLoadNrmMtxIndx3x3(id, GX_PNMTX0);
            }
        }
        sPreTextureMatrices.SetCurrentMtx(id);
    } else {
        sCurrentMatrix.SetCurrMtx();
    }
    sGenMode.LoadXF();
    shape.CallPrimitiveDisplayList(sSync.Get());
    if (isEnvelope) {
        sCurrentMatrix.Invalidate();
    }
}

void SetViewPosNrmMtxArray(const math::MTX34* positions, const math::MTX33* normals, const math::MTX34* textures) {
    sNodeMatrices.SetViewPosNrmMtxArray(positions, normals, textures);
}

const math::MTX33* GetViewNrmMtxPtr(u32 id) {
    return sNodeMatrices.GetViewNrmMtxPtr(id);
}

namespace {

IndMtxOpStd sDefaultOperation;
IndMtxOp* sIndirectOperation = &sDefaultOperation;

} // namespace

IndMtxOp* GetIndMtxOp() {
    return sIndirectOperation;
}

void SetFog(const Fog fog, int index) {
    sFogs.SetFog(fog, index);
}

void LoadFog(int index) {
    sFogs.LoadFog(index);
}

void SetLightSetting(const LightSetting& setting) {
    sLights.SetLightSetting(setting);
}

const LightObj* GetLightObj(int index) {
    return sLights.GetLightObj(index);
}

void LoadLightSet(int index, u32* diffuseColorLights, u32* diffuseAlphaLights, u32* specularColorLights,
                  u32* specularAlphaLights, AmbLightObj* ambient) {
    sLights.LoadLightSet(index, diffuseColorLights, diffuseAlphaLights, specularColorLights, specularAlphaLights,
                         ambient);
}

void SetCameraProjMtx(const Camera& camera, int index, bool isCurrent) {
    sCameras.SetCameraProjMtx(camera, index, isCurrent);
}

const math::MTX34* GetCameraMtxPtr() {
    return sCameras.GetCameraMtxPtr();
}

const math::MTX34* GetInvCameraMtxPtr() {
    return sCameras.GetInvCameraMtxPtr();
}

const math::MTX34* GetCameraMtxPtr(int index) {
    return sCameras.GetCameraMtxPtr(index);
}

const math::MTX34* GetProjectionTexMtxPtr() {
    return sCameras.GetProjectionTexMtxPtr();
}

const math::MTX34* GetProjectionTexMtxPtr(int index) {
    return sCameras.GetProjectionTexMtxPtr(index);
}

const math::MTX34* GetEnvironmentTexMtxPtr() {
    return sCameras.GetEnvironmentTexMtxPtr();
}

void SetRenderModeObj(const GXRenderModeObj& mode) {
    sRenderMode = mode;
}

const GXRenderModeObj* GetRenderModeObj() {
    return &sRenderMode;
}

void Invalidate(u32 what) {
    if (what & INVALIDATE_TEX) {
        sTextures.Invalidate();
        sTexCoordScale.Invalidate();
    }
    if (what & INVALIDATE_TLUT) {
        sPalettes.Invalidate();
    }
    if (what & INVALIDATE_TEV) {
        sTexCoordScale.Invalidate();
        sTev.Invalidate();
    }
    if (what & INVALIDATE_GENMODE) {
        sGenMode.Invalidate();
    }
    if (what & INVALIDATE_SHP) {
        sShape.Invalidate();
    }
    if (what & INVALIDATE_CURRMTX) {
        sCurrentMatrix.Invalidate();
    }
    if (what & INVALIDATE_TEXMTX) {
        sPreTextureMatrices.Invalidate();
        sPostTextureMatrices.Invalidate();
    }
    if (what & INVALIDATE_MISC) {
        sMisc.Invalidate();
    }
    if (what & INVALIDATE_FOG) {
        sFogs.Invalidate();
    }
    if (what & INVALIDATE_LIGHT) {
        sLights.Invalidate();
    }
    if (what & INVALIDATE_POSMTX) {
        sNodeMatrices.Invalidate();
    }
    sSync.Invalidate();
}

IndMtxOpStd::IndMtxOpStd() {
    math::MTX34Identity(&matrices_[0]);
    math::MTX34Identity(&matrices_[1]);
    math::MTX34Identity(&matrices_[2]);
    isValid_[0] = isValid_[1] = isValid_[2] = false;
    reserved_ = 0;
}

// The light is already as the camera sees it
void IndMtxOpStd::SetNrmMapMtx(GXIndTexMtxID id, const math::VEC3* light, const math::MTX34* normals,
                               ResMatMiscData::IndirectMethod method) {
    if (id >= GX_ITM_0 && id <= GX_ITM_2 && method != ResMatMiscData::INDIRECT_WARP &&
        method != ResMatMiscData::INDIRECT_FUR) {
        u32 i = id - GX_ITM_0;
        isValid_[i] = true;
        if (light != NULL) {
            matrices_[i].m[0][0] = 0.5f * -light->x;
            matrices_[i].m[0][1] = 0.5f * -light->y;
            matrices_[i].m[0][2] = 0.5f * -light->z;
            if (method == ResMatMiscData::INDIRECT_NORMAL_MAP_SPECULAR) {
                math::VEC3 half(light->x, light->y, light->z - 1.0f);
                math::VEC3Normalize(&half, &half);
                matrices_[i].m[1][0] = 0.5f * -half.x;
                matrices_[i].m[1][1] = 0.5f * -half.y;
                matrices_[i].m[1][2] = 0.5f * -half.z;
            } else {
                matrices_[i].m[1][0] = matrices_[i].m[1][1] = matrices_[i].m[1][2] = 0.0f;
            }
            math::MTX34Mult(&matrices_[i], &matrices_[i], normals);
        } else {
            math::MTX34Zero(&matrices_[i]);
        }
    }
}

void IndMtxOpStd::Reset() {
    math::MTX34Identity(&matrices_[0]);
    math::MTX34Identity(&matrices_[1]);
    math::MTX34Identity(&matrices_[2]);
    isValid_[0] = isValid_[1] = isValid_[2] = false;
}

void IndMtxOpStd::operator()(IndTexMtxInfo* info) {
    if (isValid_[0]) {
        info->SetMtx(GX_ITM_0, matrices_[0]);
    }
    if (isValid_[1]) {
        info->SetMtx(GX_ITM_1, matrices_[1]);
    }
    if (isValid_[2]) {
        info->SetMtx(GX_ITM_2, matrices_[2]);
    }
}

} // namespace G3DState
} // namespace g3d
} // namespace nw4r
