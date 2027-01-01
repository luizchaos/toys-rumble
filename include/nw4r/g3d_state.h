#ifndef NW4R_G3D_STATE_H
#define NW4R_G3D_STATE_H

#include "nw4r/g3d_resanm.h"

// What the graphics processor has now, so the library does not load it again

namespace nw4r {
namespace g3d {
namespace detail {

// The matrices of the textures that depend on the scene. -1 for the camera or the light that is not used.
namespace ScnDependentMtxFunc {

void EnvironmentMapping(math::MTX34* matrix, s8 camera, s8 light);
void ProjectionMapping(math::MTX34* matrix, s8 camera, s8 light);
void EnvironmentSpecularMapping(math::MTX34* matrix, s8 camera, s8 light);
void DefaultMapping(math::MTX34* matrix, s8 camera, s8 light);

} // namespace ScnDependentMtxFunc
} // namespace detail

namespace G3DState {

enum {
    INDIRECT_MATRIX_COUNT = 3,
};

typedef void (*ScnDependentTexMtxFuncPtr)(math::MTX34* matrix, s8 camera, s8 light);

// The matrices of the indirect textures that change
struct IndTexMtxInfo {
    u32 flags; // One bit for each matrix
    math::MTX34 matrices[INDIRECT_MATRIX_COUNT];

    IndTexMtxInfo() : flags(0) {}
    explicit IndTexMtxInfo(const ResMatIndMtxAndScale matrices);

    void FifoSend() const;
    void SetMtx(GXIndTexMtxID id, const math::MTX34& matrix);
};

class IndMtxOp {
public:
    virtual void operator()(IndTexMtxInfo* info) = 0;
    virtual ~IndMtxOp() {}
    virtual void Reset() = 0;
    virtual void SetNrmMapMtx(GXIndTexMtxID id, const math::VEC3* light, const math::MTX34* normals,
                              ResMatMiscData::IndirectMethod method) = 0;
};

class IndMtxOpStd : public IndMtxOp {
public:
    IndMtxOpStd();

    virtual void operator()(IndTexMtxInfo* info);
    virtual ~IndMtxOpStd() {}
    virtual void Reset();
    virtual void SetNrmMapMtx(GXIndTexMtxID id, const math::VEC3* light, const math::MTX34* normals,
                              ResMatMiscData::IndirectMethod method);

private:
    bool isValid_[INDIRECT_MATRIX_COUNT];
    u8 reserved_;
    math::MTX34 matrices_[INDIRECT_MATRIX_COUNT];
};

void LoadResMatMisc(const ResMatMisc misc);
void LoadResTexObj(const ResTexObj textures);
void LoadResTlutObj(const ResTlutObj palettes);
void LoadResGenMode(const ResGenMode mode);
void LoadResTev(const ResTev tev);
void LoadResMatPix(const ResMatPix pixels);
void LoadResMatTevColor(const ResMatTevColor colors);
void LoadResMatIndMtxAndScale(const ResMatIndMtxAndScale matrices);
void LoadResMatIndMtxAndScale(const ResMatIndMtxAndScale matrices, IndMtxOp& operation);
// The masks say which lights reach each channel
void LoadResMatChan(const ResMatChan channels, u32 diffuseColorLights, u32 diffuseAlphaLights, u32 specularColorLights,
                    u32 specularAlphaLights, GXColor ambient, bool isLightOff);
void LoadResMatTexCoordGen(const ResMatTexCoordGen generators);
void LoadResTexSrt(const ResTexSrt transforms);
void LoadResShpPrePrimitive(const ResShp shape);
void LoadResShpPrimitive(const ResShp shape, const math::MTX34* positions, const math::MTX34* normals);

const math::MTX33* GetViewNrmMtxPtr(u32 id);
IndMtxOp* GetIndMtxOp();
void LoadFog(int index);
const LightObj* GetLightObj(int index);
// Returns in the masks the lights of a set, after loading them
void LoadLightSet(int index, u32* diffuseColorLights, u32* diffuseAlphaLights, u32* specularColorLights,
                  u32* specularAlphaLights, AmbLightObj* ambient);

const math::MTX34* GetCameraMtxPtr(); // Of the current camera
const math::MTX34* GetInvCameraMtxPtr();
const math::MTX34* GetCameraMtxPtr(int index);
const math::MTX34* GetProjectionTexMtxPtr();
const math::MTX34* GetProjectionTexMtxPtr(int index);
const math::MTX34* GetEnvironmentTexMtxPtr();

} // namespace G3DState
} // namespace g3d
} // namespace nw4r

#endif
