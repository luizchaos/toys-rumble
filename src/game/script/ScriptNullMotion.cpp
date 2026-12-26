// The functions that the scripts use for the motions of the objects without a model
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptArguments.h"
#include "game/world/CNullObj.h"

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

int PlayNullMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine);
    CNullObj* object = DynamicCast<CNullObj>(game->PopWorldObj());
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int PlayNullMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int RequestNullMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, -1.0f);
    CNullObj* object = DynamicCast<CNullObj>(game->PopWorldObj());
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->RequestMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int RequestNullMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->RequestMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int RequestNextNullMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, -1.0f);
    CNullObj* object = DynamicCast<CNullObj>(game->PopWorldObj());
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->RequestNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int RequestNextNullMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->RequestNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int GetNullMotionLength(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const char* name = PopText(engine);
    CNullObj* object = DynamicCast<CNullObj>(game->PopWorldObj());
    game->PushInt(object != NULL ? object->GetMotionLength(name) : 0);
    return 0;
}

int PauseNullMotions(NPpu::CEngine* engine) {
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->PauseMotion(true);
    }
    engine->PushNull();
    return 0;
}

int ResumeNullMotions(NPpu::CEngine* engine) {
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->PauseMotion(false);
    }
    engine->PushNull();
    return 0;
}

int StopNullMotions(NPpu::CEngine* engine) {
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->StopMotion();
    }
    engine->PushNull();
    return 0;
}

int GetNullMotionID(NPpu::CEngine* engine) {
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    int id = 0;
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->GetMotion();
        if (motion) {
            id = motion->GetID();
        }
    }
    engine->PushInt(id);
    return 0;
}

CNullObj::MotionPtr PopNullMotion(NPpu::CEngine* engine) {
    u32 id = engine->PopInt();
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CNullObj::MotionPtr motion = object->FindMotion(id);
        if (motion) {
            return motion;
        }
    }
    return CNullObj::MotionPtr();
}

int IsNullMotionStarted(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsStarted());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsNullMotionPlaying(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPlaying());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int IsNullMotionInFirstLoop(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsInFirstLoop());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsNullMotionOver(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsOver());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int HasNullMotionEnded(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->HasEnded());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int GetNullMotionFrame(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetFrame());
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetNullMotionFrameCount(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLength());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetNullMotionLoopCount(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLoopCount());
    } else {
        engine->PushInt(1);
    }
    return 0;
}

int GetNullMotionSpeed(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetSpeed());
    } else {
        engine->PushFloat(1.0f);
    }
    return 0;
}

int PauseNullMotion(NPpu::CEngine* engine) {
    {
        CNullObj::MotionPtr motion = PopNullMotion(engine);
        if (motion) {
            motion->SetPaused(true);
        }
    }
    engine->PushNull();
    return 0;
}

int ResumeNullMotion(NPpu::CEngine* engine) {
    {
        CNullObj::MotionPtr motion = PopNullMotion(engine);
        if (motion) {
            motion->SetPaused(false);
        }
    }
    engine->PushNull();
    return 0;
}

int IsNullMotionPaused(NPpu::CEngine* engine) {
    CNullObj::MotionPtr motion = PopNullMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPaused());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int SetNullMotionIgnoresAim(NPpu::CEngine* engine) {
    bool ignoresAim = engine->PopInt() != 0;
    {
        CNullObj::MotionPtr motion = PopNullMotion(engine);
        if (motion) {
            motion->SetIgnoresAim(ignoresAim);
        }
    }
    engine->PushNull();
    return 0;
}
