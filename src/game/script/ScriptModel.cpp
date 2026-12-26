// The functions that the scripts use for the motions of the models
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptArguments.h"
#include "game/world/BModelObj.h"
#include "game/world/BWorld.h"
#include "game/world/CNullObj.h"

struct MotionArguments {
    const char* name;
    float frame;
    float speed;
};

static inline MotionArguments PopMotion(NPpu::CEngine* engine, bool isWhole, float frame) {
    MotionArguments arguments;
    if (isWhole) {
        arguments.speed = engine->PopFloat();
        arguments.frame = engine->PopFloat();
    } else {
        arguments.speed = 1.0f;
        arguments.frame = frame;
    }
    arguments.name = PopText(engine);
    return arguments;
}

int PlayModelMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, false, 0.0f);
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushInt(0);
    return 0;
}

int PlayModelMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayModelMotionFor(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->PlayMotionFor(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayNextModelMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, false, -1.0f);
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->PlayNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushInt(0);
    return 0;
}

int PlayNextModelMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->PlayNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int PlayNextModelMotionFor(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->PlayNextMotionFor(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int EnqueueModelMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, false, -1.0f);
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->EnqueueMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushInt(0);
    return 0;
}

int EnqueueModelMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->EnqueueMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int EnqueueModelMotionFor(NPpu::CEngine* engine) {
    MotionArguments arguments = PopMotion(engine, true, 0.0f);
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->EnqueueMotionFor(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushInt(0);
    return 0;
}

int GetModelMotionLength(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const char* name = PopText(engine);
    BModelObj* object = DynamicCast<BModelObj>(game->PopWorldObj());
    int length;
    if (object != NULL) {
        length = object->GetMotionLength(name);
    } else {
        length = 0;
    }
    game->PushInt(length);
    return 0;
}

int PauseModelMotions(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->PauseMotion(true);
    }
    engine->PushInt(0);
    return 0;
}

int ResumeModelMotions(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->ResumeMotion();
    }
    engine->PushInt(0);
    return 0;
}

int StopModelMotions(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        object->GetModel()->Stop();
    }
    engine->PushInt(0);
    return 0;
}

int GetModelMotionID(NPpu::CEngine* engine) {
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    int id = 0;
    if (object != NULL) {
        CModel::MotionPtr motion = object->GetModel()->GetCurrentMotion();
        if (motion) {
            id = motion->GetID();
        }
    }
    engine->PushInt(id);
    return 0;
}

CModel::MotionPtr PopModelMotion(NPpu::CEngine* engine) {
    u32 id = engine->PopInt();
    BModelObj* object = DynamicCast<BModelObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        CModel::MotionPtr motion = object->GetModel()->FindMotion(id);
        if (motion) {
            return motion;
        }
    }
    return CModel::MotionPtr();
}

int IsModelMotionStarted(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsStarted());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsModelMotionPlaying(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPlaying());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int IsModelMotionInFirstLoop(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsInFirstLoop());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsModelMotionOver(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsOver());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int HasModelMotionEnded(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->HasEnded());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int GetModelMotionFrame(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetCurrentFrame());
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetModelMotionFrameCount(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLength());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetModelMotionLoopCount(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLoopCount());
    } else {
        engine->PushInt(1);
    }
    return 0;
}

int GetModelMotionSpeed(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetSpeed());
    } else {
        engine->PushFloat(1.0f);
    }
    return 0;
}

int PauseModelMotion(NPpu::CEngine* engine) {
    {
        CModel::MotionPtr motion = PopModelMotion(engine);
        if (motion) {
            motion->Pause();
        }
    }
    engine->PushInt(0);
    return 0;
}

int ResumeModelMotion(NPpu::CEngine* engine) {
    {
        CModel::MotionPtr motion = PopModelMotion(engine);
        if (motion) {
            motion->Resume();
        }
    }
    engine->PushInt(0);
    return 0;
}

int IsModelMotionPaused(NPpu::CEngine* engine) {
    CModel::MotionPtr motion = PopModelMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPaused());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int NewNullObj(NPpu::CEngine* engine) {
    std::tr1::shared_ptr<CNullObj> object(new CNullObj(CNullObj::TYPE));
    object->SwapRegister(static_cast<CPpuEngine*>(engine)->GetRegister());
    BWorld* world = static_cast<CPpuEngine*>(engine)->GetWorld();
    bool isAdded = world->Add(object);
    if (isAdded) {
        engine->PushInt(object->GetID());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int SetNullObjTarget(NPpu::CEngine* engine) {
    BWorldObj* target = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    CNullObj* object = DynamicCast<CNullObj>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (object != NULL) {
        if (target != NULL) {
            object->SetTarget(target->shared_from_this());
        } else {
            object->SetTarget(std::tr1::shared_ptr<BWorldObj>());
        }
    }
    engine->PushInt(0);
    return 0;
}

int LoadNullObjAnimations(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const char* name = PopText(engine);
    CNullObj* object = DynamicCast<CNullObj>(game->PopWorldObj());
    if (object != NULL && name != NULL) {
        std::string path(name);
        object->LoadAnimations(("5:" + path).c_str(), false);
    }
    game->PushInt(0);
    return 0;
}
