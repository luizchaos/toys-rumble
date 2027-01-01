#ifndef NW4R_EF_EMITFORM_H
#define NW4R_EF_EMITFORM_H

#include "nw4r/ef_res.h"

// The shapes where the particles appear

namespace nw4r {
namespace ef {

class Emitter;
class ParticleManager;

class EmitterForm {
public:
    EmitterForm() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space) = 0;

    void CalcVelocity(math::VEC3* velocity, Emitter* emitter, const math::VEC3& position, const math::VEC3& normal,
                      const math::VEC3& fromOrigin, const math::VEC3& fromYAxis) const;
    u16 CalcLife(u16 life, float random, Emitter* emitter);
};

class EmitterFormDisc : public EmitterForm {
public:
    EmitterFormDisc() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space);
};

class EmitterFormLine : public EmitterForm {
public:
    EmitterFormLine() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space);
};

class EmitterFormCylinder : public EmitterForm {
public:
    EmitterFormCylinder() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space);

private:
    void EmissionSub(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                     float lifeRandom, const math::MTX34* space, float sizeX, float sizeY, float sizeZ, float angle,
                     float angleStep, float startAngle, float height);
};

class EmitterFormSphere : public EmitterForm {
public:
    EmitterFormSphere() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space);
};

class EmitterFormTorus : public EmitterForm {
public:
    EmitterFormTorus() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space);
};

class EmitterFormCube : public EmitterForm {
public:
    EmitterFormCube() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space);

private:
    void EmissionSub(math::VEC3& position, math::VEC3& normal, Emitter* emitter, ParticleManager* manager, u16 life,
                     float lifeRandom, const math::MTX34* space);
};

class EmitterFormPoint : public EmitterForm {
public:
    EmitterFormPoint() {}

    virtual void Emission(Emitter* emitter, ParticleManager* manager, int count, u32 flags, float* parameters, u16 life,
                          float lifeRandom, const math::MTX34* space);
};

class EmitFormBuilder {
public:
    virtual EmitterForm* Create(EmitFormType type);
};

} // namespace ef
} // namespace nw4r

#endif
