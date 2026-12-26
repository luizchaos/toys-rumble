// The functions that the scripts use for the motions of the cameras
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptArguments.h"
#include "game/world/BWorldCamera.h"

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

int PlayCameraMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine);
    BWorldCamera* camera = DynamicCast<BWorldCamera>(game->PopWorldObj());
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int PlayCameraMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->PlayMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int RequestCameraMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, -1.0f);
    BWorldCamera* camera = DynamicCast<BWorldCamera>(game->PopWorldObj());
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->RequestMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int RequestCameraMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->RequestMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int RequestNextCameraMotion(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    MotionArguments arguments = PopMotion(engine, -1.0f);
    BWorldCamera* camera = DynamicCast<BWorldCamera>(game->PopWorldObj());
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->RequestNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            game->PushInt(motion->GetID());
            return 0;
        }
    }
    game->PushNull();
    return 0;
}

int RequestNextCameraMotionAt(NPpu::CEngine* engine) {
    MotionArguments arguments = PopWholeMotion(engine);
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->RequestNextMotion(arguments.name, arguments.frame, arguments.speed);
        if (motion) {
            engine->PushInt(motion->GetID());
            return 0;
        }
    }
    engine->PushNull();
    return 0;
}

int GetCameraMotionLength(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const char* name = PopText(engine);
    BWorldCamera* camera = DynamicCast<BWorldCamera>(game->PopWorldObj());
    game->PushInt(camera != NULL ? camera->GetMotionLength(name) : 0);
    return 0;
}

int PauseCameraMotions(NPpu::CEngine* engine) {
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (camera != NULL) {
        camera->PauseMotion(true);
    }
    engine->PushNull();
    return 0;
}

int ResumeCameraMotions(NPpu::CEngine* engine) {
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (camera != NULL) {
        camera->PauseMotion(false);
    }
    engine->PushNull();
    return 0;
}

int StopCameraMotions(NPpu::CEngine* engine) {
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (camera != NULL) {
        camera->StopMotion();
    }
    engine->PushNull();
    return 0;
}

int GetCameraMotionID(NPpu::CEngine* engine) {
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    int id = 0;
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->GetMotion();
        if (motion) {
            id = motion->GetID();
        }
    }
    engine->PushInt(id);
    return 0;
}

BWorldCamera::MotionPtr PopCameraMotion(NPpu::CEngine* engine) {
    u32 id = engine->PopInt();
    BWorldCamera* camera = DynamicCast<BWorldCamera>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (camera != NULL) {
        BWorldCamera::MotionPtr motion = camera->FindMotion(id);
        if (motion) {
            return motion;
        }
    }
    return BWorldCamera::MotionPtr();
}

int IsCameraMotionStarted(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsStarted());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsCameraMotionPlaying(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPlaying());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int IsCameraMotionInFirstLoop(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsInFirstLoop());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int IsCameraMotionOver(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsOver());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int HasCameraMotionEnded(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->HasEnded());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int GetCameraMotionFrame(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetFrame());
    } else {
        engine->PushFloat(0.0f);
    }
    return 0;
}

int GetCameraMotionFrameCount(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLength());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetCameraMotionLoopCount(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->GetLoopCount());
    } else {
        engine->PushInt(1);
    }
    return 0;
}

int GetCameraMotionSpeed(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushFloat(motion->GetSpeed());
    } else {
        engine->PushFloat(1.0f);
    }
    return 0;
}

int PauseCameraMotion(NPpu::CEngine* engine) {
    {
        BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
        if (motion) {
            motion->SetPaused(true);
        }
    }
    engine->PushNull();
    return 0;
}

int ResumeCameraMotion(NPpu::CEngine* engine) {
    {
        BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
        if (motion) {
            motion->SetPaused(false);
        }
    }
    engine->PushNull();
    return 0;
}

int IsCameraMotionPaused(NPpu::CEngine* engine) {
    BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
    if (motion) {
        engine->PushInt(motion->IsPaused());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int SetCameraMotionIgnoresAim(NPpu::CEngine* engine) {
    bool ignoresAim = engine->PopInt() != 0;
    {
        BWorldCamera::MotionPtr motion = PopCameraMotion(engine);
        if (motion) {
            motion->SetIgnoresAim(ignoresAim);
        }
    }
    engine->PushNull();
    return 0;
}

// The switches of the debug menu, with the values that the players have
int DebugIsDropRateUp(NPpu::CEngine* engine) {
    engine->PushInt(false);
    return 0;
}

int DebugIsCriticalRateUp(NPpu::CEngine* engine) {
    engine->PushInt(false);
    return 0;
}

int DebugIsNormalDropOn(NPpu::CEngine* engine) {
    engine->PushInt(true);
    return 0;
}

int DebugIsCriticalOn(NPpu::CEngine* engine) {
    engine->PushInt(true);
    return 0;
}

int DebugIsSoundTest(NPpu::CEngine* engine) {
    engine->PushInt(false);
    return 0;
}
