#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

Particle::Particle() {}

Particle::~Particle() {}

void Particle::SendClosing() {
    manager->Closing(this);
}

void Particle::DestroyFunc() {}

void ParticleParameter::Initialize(ParticleParameterDesc* desc, ParticleManager* manager) {
    int i, j;
    for (i = 0; i < COLOR_LAYER_COUNT; i++) {
        for (j = 0; j < COLOR_COUNT; j++) {
            colors[i][j] = desc->colors[i][j];
        }
    }
    size = desc->size;
    scale = desc->scale;
    rotation = desc->rotation;

    for (i = 0; i < AXIS_COUNT; i++) {
        float radians = desc->rotationOffset[i];
        if (desc->rotationOffsetRandom[i] > 0) {
            radians += desc->rotationOffsetRandom[i] *
                       (radians * (2.0f * manager->emitter->random.RandFloat() - 1.0f)) / 100.0f;
        }
        rotationOffset[i] = RadiansToIndex(radians);
    }

    for (i = 0; i < TEXTURE_LAYER_COUNT; i++) {
        textures[i] = desc->textures[i];
        textureScales[i] = desc->textureScales[i];
        textureRotations[i] = desc->textureRotations[i];
        textureTranslations[i] = desc->textureTranslations[i];
    }
    textureWrap = desc->textureWrap;
    textureReverse = desc->textureReverse;
    alphaReference0 = desc->alphaReference0;
    alphaReference1 = desc->alphaReference1;
    collisionStatus = 0;
}

bool Particle::Initialize(u16 life, math::VEC3 position, math::VEC3 velocity, ParticleManager* manager,
                          const math::MTX34* space, float momentum, const EmitterInheritSetting* inherit,
                          Particle* reference) {
    ReferencedObject::Initialize();
    if (life == 0) {
        life = 1;
    }
    this->manager = manager;
    manager->Ref();
    evaluateStatus = EVALUATE_WAIT;
    remainingCalcs = 0;

    Resource::GetInstance();
    EmitterDesc* emitterDesc = manager->resource->GetEmitterDesc();
    ParticleParameterDesc* desc = manager->resource->GetParticleParameterDesc();
    parameter.Initialize(desc, manager);
    parameter.momentum = momentum;
    tick = 0;
    randomSeed = manager->emitter->random.Rand();
    this->life = life;
    parameter.alphaFlickRandom = (manager->emitter->random.Rand() % 254) - 126;
    parameter.position = position;
    parameter.previousPosition = parameter.position;
    parameter.velocity = velocity;

    const math::VEC3* effectVelocity = manager->emitter->effect->GetVelocity();
    if (effectVelocity->x != 0.0f || effectVelocity->y != 0.0f || effectVelocity->z != 0.0f) {
        math::MTX34 toEmitter;
        manager->emitter->CalcGlobalMtx(&toEmitter);
        math::MTX34Inv(&toEmitter, &toEmitter);
        toEmitter.m[0][3] = toEmitter.m[1][3] = toEmitter.m[2][3] = 0.0f;
        math::VEC3 local;
        math::VEC3Transform(&local, &toEmitter, effectVelocity);
        parameter.velocity += local;
    }

    if (space != NULL) {
        math::VEC3Transform(&parameter.position, space, &parameter.position);
        math::MTX34 direction(*space);
        direction.m[0][3] = direction.m[1][3] = direction.m[2][3] = 0.0f;
        math::VEC3Transform(&parameter.velocity, &direction, &parameter.velocity);
    }

    previousAxis = math::VEC3(2.0f, 0.0f, 0.0f);

    if (reference != NULL && inherit != NULL) {
        if (inherit->speed != 0) {
            math::VEC3 speed;
            math::MTX34 mtx;
            reference->manager->CalcGlobalMtx(&mtx);
            mtx.m[0][3] = mtx.m[1][3] = mtx.m[2][3] = 0.0f;
            math::VEC3Transform(&speed, &mtx, &reference->parameter.velocity);
            this->manager->CalcGlobalMtx(&mtx);
            mtx.m[0][3] = mtx.m[1][3] = mtx.m[2][3] = 0.0f;
            math::MTX34Inv(&mtx, &mtx);
            math::VEC3Transform(&speed, &mtx, &speed);
            parameter.velocity.x += speed.x * inherit->speed * (1.0f / 100.0f);
            parameter.velocity.y += speed.y * inherit->speed * (1.0f / 100.0f);
            parameter.velocity.z += speed.z * inherit->speed * (1.0f / 100.0f);
        }

        if (inherit->scale != 0) {
            parameter.size.x = inherit->scale * reference->Draw_GetSizeX() * (1.0f / 100.0f);
            parameter.size.y = inherit->scale * reference->Draw_GetSizeY() * (1.0f / 100.0f);
        }

        if (inherit->alpha != 0) {
            GXColor primary = {255, 255, 255, 255};
            GXColor secondary = {255, 255, 255, 255};
            reference->manager->Draw_ModifyColor(reference, &primary, &secondary);

            for (int i = 0; i < COLOR_LAYER_COUNT; i++) {
                if (inherit->alphaFlagsPrimary != 0) {
                    u32 alpha = 255;
                    if (inherit->alphaFlagsPrimary & EmitterInheritSetting::ALPHA_PRIMARY) {
                        alpha = (reference->parameter.colors[i][COLOR_PRIMARY].a + 1) * 255;
                        alpha >>= 8;
                    }
                    if (inherit->alphaFlagsPrimary & EmitterInheritSetting::ALPHA_SECONDARY) {
                        alpha = alpha * reference->parameter.colors[i][COLOR_SECONDARY].a + 255;
                        alpha >>= 8;
                    }
                    if (inherit->alphaFlagsPrimary & EmitterInheritSetting::ALPHA_FLICK) {
                        u32 flick = alpha * reference->GetAlphaFlick() + 255;
                        alpha = flick * primary.a + 255;
                        alpha >>= 16;
                    }
                    parameter.colors[i][COLOR_PRIMARY].a = alpha * inherit->alpha / 100;
                }

                if (inherit->alphaFlagsSecondary != 0) {
                    u32 alpha = 255;
                    if (inherit->alphaFlagsSecondary & EmitterInheritSetting::ALPHA_PRIMARY) {
                        alpha = (reference->parameter.colors[i][COLOR_PRIMARY].a + 1) * 255;
                        alpha >>= 8;
                    }
                    if (inherit->alphaFlagsSecondary & EmitterInheritSetting::ALPHA_SECONDARY) {
                        alpha = alpha * reference->parameter.colors[i][COLOR_SECONDARY].a + 255;
                        alpha >>= 8;
                    }
                    if (inherit->alphaFlagsSecondary & EmitterInheritSetting::ALPHA_FLICK) {
                        u32 flick = alpha * reference->GetAlphaFlick() + 255;
                        alpha = flick * primary.a + 255;
                        alpha >>= 16;
                    }
                    parameter.colors[i][COLOR_SECONDARY].a = alpha * inherit->alpha / 100;
                }
            }
        }

        if (inherit->color != 0) {
            for (int i = 0; i < COLOR_LAYER_COUNT; i++) {
                for (int j = 0; j < COLOR_COUNT; j++) {
                    GXColor color;
                    color.r = reference->parameter.colors[i][j].r;
                    color.g = reference->parameter.colors[i][j].g;
                    color.b = reference->parameter.colors[i][j].b;
                    parameter.colors[i][j].r = color.r * inherit->color / 100;
                    parameter.colors[i][j].g = color.g * inherit->color / 100;
                    parameter.colors[i][j].b = color.b * inherit->color / 100;
                }
            }
        }

        if (inherit->flags & EmitterInheritSetting::INHERIT_ROTATION) {
            float radians;
            radians = reference->parameter.rotation.x;
            radians += EF_INDEX_TO_RADIANS(reference->parameter.rotationOffset[AXIS_X]);
            parameter.rotationOffset[AXIS_X] = RadiansToIndex(radians);
            radians = reference->parameter.rotation.y;
            radians += EF_INDEX_TO_RADIANS(reference->parameter.rotationOffset[AXIS_Y]);
            parameter.rotationOffset[AXIS_Y] = RadiansToIndex(radians);
            radians = reference->parameter.rotation.z;
            radians += EF_INDEX_TO_RADIANS(reference->parameter.rotationOffset[AXIS_Z]);
            parameter.rotationOffset[AXIS_Z] = RadiansToIndex(radians);
        }
    }
    return true;
}

// A periodic change of the alpha. 255 is no change.
u8 Particle::GetAlphaFlick() const {
    const EmitterDesc* desc = manager->resource->GetEmitterDesc();
    const EmitterDrawSetting& setting = desc->drawSetting;
    u32 longCycle;
    u16 cycle;
    u16 position;
    s16 alpha;

    if (setting.alphaFlickType == EmitterDrawSetting::FLICK_NONE) {
        return 255;
    }

    longCycle = setting.alphaFlickCycle +
                setting.alphaFlickCycle * parameter.alphaFlickRandom * setting.alphaFlickRandom / 12700;
    if (longCycle <= 0xFFFF) {
        cycle = longCycle;
    } else {
        cycle = 0xFFFF;
    }
    position = (tick - 1) % cycle;
    alpha = 0;

    switch (setting.alphaFlickType) {
    case EmitterDrawSetting::FLICK_TRIANGLE:
        if (position * 2 <= cycle) {
            alpha = 128 - setting.alphaFlickAmplitude + setting.alphaFlickAmplitude * (position * 4) / cycle;
        } else {
            alpha = 128 + setting.alphaFlickAmplitude * 3 + -(setting.alphaFlickAmplitude * position * 4) / cycle;
        }
        break;
    case EmitterDrawSetting::FLICK_SAWTOOTH_DOWN:
        alpha = 128 + setting.alphaFlickAmplitude + -(setting.alphaFlickAmplitude * position * 2) / cycle;
        break;
    case EmitterDrawSetting::FLICK_SAWTOOTH_UP:
        alpha = 128 - setting.alphaFlickAmplitude + setting.alphaFlickAmplitude * (position * 2) / cycle;
        break;
    case EmitterDrawSetting::FLICK_SQUARE:
        if (position * 2 <= cycle) {
            alpha = 128 + setting.alphaFlickAmplitude;
        } else {
            alpha = 128 - setting.alphaFlickAmplitude;
        }
        break;
    case EmitterDrawSetting::FLICK_SINE:
        alpha = 128 + setting.alphaFlickAmplitude * math::SinRad(2 * EF_PI * position / cycle);
        break;
    default:
        break;
    }

    if (alpha < 0) {
        alpha = 0;
    }
    if (alpha > 255) {
        alpha = 255;
    }
    return alpha;
}

} // namespace ef
} // namespace nw4r
