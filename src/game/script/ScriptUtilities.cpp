// The functions that the scripts use for calculations, and some of the objects
#include <math.h>
#include <stdlib.h>

#include "game/core/Math.h"
#include "game/core/Random.h"
#include "game/script/CPpuEngine.h"
#include "game/ui/CTextWorldObjStat.h"
#include "game/ui/IWorldObjStatDisplay.h"
#include "game/world/BModelObj.h"
#include "game/world/IGameMap.h"
#include "nw4r/math.h"

int ScriptWrapSignedAngle(NPpu::CEngine* engine) {
    engine->PushFloat(WrapSignedAngle(engine->PopFloat()));
    return 0;
}

int ScriptWrapAngle(NPpu::CEngine* engine) {
    engine->PushFloat(WrapAngle(engine->PopFloat()));
    return 0;
}

int ScriptRandomInt(NPpu::CEngine* engine) {
    int max = engine->PopInt();
    int min = engine->PopInt();
    engine->PushInt(Random::GetInt(min, max));
    return 0;
}

int ScriptRandomFloat(NPpu::CEngine* engine) {
    float max = engine->PopFloat();
    float min = engine->PopFloat();
    engine->PushFloat(Random::GetFloat(min, max));
    return 0;
}

int ScriptRandomChance(NPpu::CEngine* engine) {
    engine->PushInt(Random::GetChance(engine->PopFloat()));
    return 0;
}

int ScriptFloor(NPpu::CEngine* engine) {
    engine->PushFloat(floor(engine->PopFloat()));
    return 0;
}

int ScriptCeil(NPpu::CEngine* engine) {
    engine->PushFloat(ceil(engine->PopFloat()));
    return 0;
}

int ScriptRound(NPpu::CEngine* engine) {
    engine->PushFloat(roundf(engine->PopFloat()));
    return 0;
}

// The angles of the scripts are in degrees
int ScriptSin(NPpu::CEngine* engine) {
    engine->PushFloat(nw4r::math::SinDeg(engine->PopFloat()));
    return 0;
}

int ScriptCos(NPpu::CEngine* engine) {
    engine->PushFloat(nw4r::math::CosDeg(engine->PopFloat()));
    return 0;
}

int ScriptTan(NPpu::CEngine* engine) {
    engine->PushFloat(tan(engine->PopFloat() * (3.1415927f / 180.0f)));
    return 0;
}

int ScriptAtan2(NPpu::CEngine* engine) {
    float x = engine->PopFloat();
    float y = engine->PopFloat();
    if (x == 0.0f && y == 0.0f) {
        engine->PushFloat(0.0f);
    } else {
        engine->PushFloat(WrapSignedAngle(nw4r::math::Atan2Deg(y, x)));
    }
    return 0;
}

int ScriptSqrt(NPpu::CEngine* engine) {
    float value = engine->PopFloat();
    if (value < 0.0f) {
        engine->PushFloat(0.0f);
    } else {
        engine->PushFloat(sqrt(value));
    }
    return 0;
}

int ScriptAbs(NPpu::CEngine* engine) {
    engine->PushFloat(__fabs(engine->PopFloat()));
    return 0;
}

int ScriptMod(NPpu::CEngine* engine) {
    float divisor = engine->PopFloat();
    float value = engine->PopFloat();
    engine->PushFloat(fmod(value, divisor));
    return 0;
}

int ScriptPow(NPpu::CEngine* engine) {
    float exponent = engine->PopFloat();
    float value = engine->PopFloat();
    engine->PushFloat(pow(value, exponent));
    return 0;
}

int ScriptSquare(NPpu::CEngine* engine) {
    float value = engine->PopFloat();
    engine->PushFloat(value * value);
    return 0;
}

int ScriptDivide(NPpu::CEngine* engine) {
    NPpu::CValue* results = engine->PopReference();
    int divisor = engine->PopInt();
    int value = engine->PopInt();
    div_t result = div(value, divisor);
    results[0].SetInt(result.quot);
    results[1].SetInt(result.rem);
    engine->PushInt(0);
    return 0;
}

int ScriptToInt(NPpu::CEngine* engine) {
    engine->PushInt(static_cast<int>(engine->PopFloat()));
    return 0;
}

int ShowObjectText(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const wchar_t* text = game->PopWString();
    s32 kind = game->PopInt();
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    if (object != NULL) {
        std::tr1::shared_ptr<CTextWorldObjStat> stat(new CTextWorldObjStat);
        stat->Load(kind, text, false);
        object->AddStat(stat);
        GetGameMap()->GetWorldObjStatDisplay()->Add(object);
    }
    game->PushInt(0);
    return 0;
}

int SetObjectBoundsEnabled(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    bool isEnabled = game->PopInt() != 0;
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    if (object != NULL) {
        object->SetBoundsEnabled(isEnabled);
    }
    game->PushInt(0);
    return 0;
}

int SetObjectBaseMtx(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    NPpu::CValue* values = game->PopReference();
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    if (object != NULL) {
        nw4r::math::MTX34 mtx;
        for (int i = 0; i < 12; ++i) {
            mtx.a[i] = values[i].ToFloat();
        }
        object->SetBaseMtx(mtx);
    }
    game->PushInt(0);
    return 0;
}

int ClearObjectBaseMtx(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    if (object != NULL) {
        object->ClearBaseMtx();
    }
    game->PushInt(0);
    return 0;
}
