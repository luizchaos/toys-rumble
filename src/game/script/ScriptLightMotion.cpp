// The functions that the scripts use for the motions of the lights
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptArguments.h"
#include "game/world/BWorldLightSet.h"

struct MotionArguments {
    const char* name;
    float frame;
    float speed;
};

static inline MotionArguments PopMotion(NPpu::CEngine* engine, float frame = 0.0f) {
    MotionArguments arguments;
    arguments.speed = 1.0f;
    arguments.frame = frame;
    arguments.name = PopText(engine);
    return arguments;
}

static inline MotionArguments PopWholeMotion(NPpu::CEngine* engine) {
    MotionArguments arguments;
    arguments.speed = engine->PopFloat();
    arguments.frame = engine->PopFloat();
    arguments.name = PopText(engine);
    return arguments;
}

int PlayLightMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine);
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(game->PopWorldObj());
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int PlayLightMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int RequestLightMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, -1.0f);
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(game->PopWorldObj());
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->RequestMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int RequestLightMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->RequestMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int RequestNextLightMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, -1.0f);
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(game->PopWorldObj());
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->RequestNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int RequestNextLightMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->RequestNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int GetLightMotionLength(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const char* name = PopText(engine);
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(game->PopWorldObj());
    game->PushInt(lights != NULL ? lights->GetMotionLength(name) : 0);
    return 0;
}

int PauseLightMotions(NPpu::CEngine* engine) {
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (lights != NULL) {
        lights->PauseMotion(true);
    }
    engine->PushNull();
    return 0;
}

int ResumeLightMotions(NPpu::CEngine* engine) {
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (lights != NULL) {
        lights->PauseMotion(false);
    }
    engine->PushNull();
    return 0;
}

int StopLightMotions(NPpu::CEngine* engine) {
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (lights != NULL) {
        lights->StopMotion();
    }
    engine->PushNull();
    return 0;
}

int GetLightMotionID(NPpu::CEngine* engine) {
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    int id = 0;
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->GetMotion();
        if (motion) {
            id = motion->GetID();
        }
    }
    engine->PushInt(id);
    return 0;
}

static BWorldLightSet::MotionPtr PopLightMotion(NPpu::CEngine* engine) {
    u32 id = engine->PopInt();
    BWorldLightSet* lights = DynamicCast<BWorldLightSet>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (lights != NULL) {
        BWorldLightSet::MotionPtr motion = lights->FindMotion(id);
        if (motion) {
            return motion;
        }
    }
    return BWorldLightSet::MotionPtr();
}

int IsLightMotionStarted(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsStarted());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsLightMotionPlaying(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPlaying());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int IsLightMotionInFirstLoop(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsInFirstLoop());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsLightMotionOver(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsOver());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int HasLightMotionEnded(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->HasEnded());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int GetLightMotionFrame(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetFrame());
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetLightMotionFrameCount(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLength());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetLightMotionLoopCount(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLoopCount());
    } else {
        engine->PushInt(1);
    }
    return 0;
}

int GetLightMotionSpeed(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetSpeed());
    } else {
        engine->PushFloat(1.0f);
    }
    return 0;
}

int PauseLightMotion(NPpu::CEngine* engine) {
    {
        BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
        if (motion) {
            motion->SetPaused(true);
        }
    }
    engine->PushNull();
    return 0;
}

int ResumeLightMotion(NPpu::CEngine* engine) {
    {
        BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
        if (motion) {
            motion->SetPaused(false);
        }
    }
    engine->PushNull();
    return 0;
}

int IsLightMotionPaused(NPpu::CEngine* engine) {
    BWorldLightSet::MotionPtr motion = PopLightMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPaused());
    } else {
        engine->PushInt(false);
    }
    return 0;
}
