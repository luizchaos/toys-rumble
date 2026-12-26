// The functions that the scripts use for the motions of any object. Each class has its own functions.
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptMotions.h"
#include "game/toys/CPii.h"
#include "game/world/BWorldCamera.h"
#include "game/world/BWorldLightSet.h"
#include "game/world/CNullObj.h"

int PlayObjectMotion(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & CPii::TYPE) {
        return PlayToyMotion(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return PlayCameraMotion(engine);
    }
    if (type & CNullObj::TYPE) {
        return PlayNullMotion(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return PlayLightMotion(engine);
    }
    return PlayModelMotion(engine);
}

int PlayObjectMotionAt(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(3);
    if (type & CPii::TYPE) {
        return PlayToyMotionAt(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return PlayCameraMotionAt(engine);
    }
    if (type & CNullObj::TYPE) {
        return PlayNullMotionAt(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return PlayLightMotionAt(engine);
    }
    return PlayModelMotionAt(engine);
}

int PlayObjectMotionFor(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(3);
    if (type & CPii::TYPE) {
        return PlayToyMotionFor(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return 0;
    }
    if (type & CNullObj::TYPE) {
        return 0;
    }
    if (type & BWorldLightSet::TYPE) {
        return 0;
    }
    return PlayModelMotionFor(engine);
}

int RequestObjectMotion(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & CPii::TYPE) {
        return PlayNextToyMotion(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return RequestCameraMotion(engine);
    }
    if (type & CNullObj::TYPE) {
        return RequestNullMotion(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return RequestLightMotion(engine);
    }
    return PlayNextModelMotion(engine);
}

int RequestObjectMotionAt(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(3);
    if (type & CPii::TYPE) {
        return PlayNextToyMotionAt(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return RequestCameraMotionAt(engine);
    }
    if (type & CNullObj::TYPE) {
        return RequestNullMotionAt(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return RequestLightMotionAt(engine);
    }
    return PlayNextModelMotionAt(engine);
}

int RequestObjectMotionFor(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(3);
    if (type & CPii::TYPE) {
        return PlayNextToyMotionFor(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return 0;
    }
    if (type & CNullObj::TYPE) {
        return 0;
    }
    if (type & BWorldLightSet::TYPE) {
        return 0;
    }
    return PlayNextModelMotionFor(engine);
}

int RequestNextObjectMotion(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & CPii::TYPE) {
        return EnqueueToyMotion(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return RequestNextCameraMotion(engine);
    }
    if (type & CNullObj::TYPE) {
        return RequestNextNullMotion(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return RequestNextLightMotion(engine);
    }
    return EnqueueModelMotion(engine);
}

int RequestNextObjectMotionAt(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(3);
    if (type & CPii::TYPE) {
        return EnqueueToyMotionAt(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return RequestNextCameraMotionAt(engine);
    }
    if (type & CNullObj::TYPE) {
        return RequestNextNullMotionAt(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return RequestNextLightMotionAt(engine);
    }
    return EnqueueModelMotionAt(engine);
}

int RequestNextObjectMotionFor(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(3);
    if (type & CPii::TYPE) {
        return EnqueueToyMotionFor(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return 0;
    }
    if (type & CNullObj::TYPE) {
        return 0;
    }
    if (type & BWorldLightSet::TYPE) {
        return 0;
    }
    return EnqueueModelMotionFor(engine);
}

int GetObjectMotionLength(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & CPii::TYPE) {
        return GetToyMotionLength(engine);
    }
    if (type & BWorldCamera::TYPE) {
        return GetCameraMotionLength(engine);
    }
    if (type & CNullObj::TYPE) {
        return GetNullMotionLength(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return GetLightMotionLength(engine);
    }
    return GetModelMotionLength(engine);
}

int PauseObjectMotions(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(0);
    if (type & BWorldCamera::TYPE) {
        return PauseCameraMotions(engine);
    }
    if (type & CNullObj::TYPE) {
        return PauseNullMotions(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return PauseLightMotions(engine);
    }
    return PauseModelMotions(engine);
}

int ResumeObjectMotions(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(0);
    if (type & BWorldCamera::TYPE) {
        return ResumeCameraMotions(engine);
    }
    if (type & CNullObj::TYPE) {
        return ResumeNullMotions(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return ResumeLightMotions(engine);
    }
    return ResumeModelMotions(engine);
}

int StopObjectMotions(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(0);
    if (type & BWorldCamera::TYPE) {
        return StopCameraMotions(engine);
    }
    if (type & CNullObj::TYPE) {
        return StopNullMotions(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return StopLightMotions(engine);
    }
    return StopModelMotions(engine);
}

int GetObjectMotionID(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(0);
    if (type & BWorldCamera::TYPE) {
        return GetCameraMotionID(engine);
    }
    if (type & CNullObj::TYPE) {
        return GetNullMotionID(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return GetLightMotionID(engine);
    }
    return GetModelMotionID(engine);
}

int IsObjectMotionStarted(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return IsCameraMotionStarted(engine);
    }
    if (type & CNullObj::TYPE) {
        return IsNullMotionStarted(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return IsLightMotionStarted(engine);
    }
    return IsModelMotionStarted(engine);
}

int IsObjectMotionPlaying(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return IsCameraMotionPlaying(engine);
    }
    if (type & CNullObj::TYPE) {
        return IsNullMotionPlaying(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return IsLightMotionPlaying(engine);
    }
    return IsModelMotionPlaying(engine);
}

int IsObjectMotionInFirstLoop(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return IsCameraMotionInFirstLoop(engine);
    }
    if (type & CNullObj::TYPE) {
        return IsNullMotionInFirstLoop(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return IsLightMotionInFirstLoop(engine);
    }
    return IsModelMotionInFirstLoop(engine);
}

int IsObjectMotionOver(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return IsCameraMotionOver(engine);
    }
    if (type & CNullObj::TYPE) {
        return IsNullMotionOver(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return IsLightMotionOver(engine);
    }
    return IsModelMotionOver(engine);
}

int HasObjectMotionEnded(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return HasCameraMotionEnded(engine);
    }
    if (type & CNullObj::TYPE) {
        return HasNullMotionEnded(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return HasLightMotionEnded(engine);
    }
    return HasModelMotionEnded(engine);
}

int GetObjectMotionFrame(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return GetCameraMotionFrame(engine);
    }
    if (type & CNullObj::TYPE) {
        return GetNullMotionFrame(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return GetLightMotionFrame(engine);
    }
    return GetModelMotionFrame(engine);
}

int GetObjectMotionFrameCount(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return GetCameraMotionFrameCount(engine);
    }
    if (type & CNullObj::TYPE) {
        return GetNullMotionFrameCount(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return GetLightMotionFrameCount(engine);
    }
    return GetModelMotionFrameCount(engine);
}

int GetObjectMotionLoopCount(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return GetCameraMotionLoopCount(engine);
    }
    if (type & CNullObj::TYPE) {
        return GetNullMotionLoopCount(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return GetLightMotionLoopCount(engine);
    }
    return GetModelMotionLoopCount(engine);
}

int GetObjectMotionSpeed(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return GetCameraMotionSpeed(engine);
    }
    if (type & CNullObj::TYPE) {
        return GetNullMotionSpeed(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return GetLightMotionSpeed(engine);
    }
    return GetModelMotionSpeed(engine);
}

int PauseObjectMotion(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return PauseCameraMotion(engine);
    }
    if (type & CNullObj::TYPE) {
        return PauseNullMotion(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return PauseLightMotion(engine);
    }
    return PauseModelMotion(engine);
}

int ResumeObjectMotion(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return ResumeCameraMotion(engine);
    }
    if (type & CNullObj::TYPE) {
        return ResumeNullMotion(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return ResumeLightMotion(engine);
    }
    return ResumeModelMotion(engine);
}

int IsObjectMotionPaused(NPpu::CEngine* engine) {
    u32 type = static_cast<CPpuEngine*>(engine)->GetObjectType(1);
    if (type & BWorldCamera::TYPE) {
        return IsCameraMotionPaused(engine);
    }
    if (type & CNullObj::TYPE) {
        return IsNullMotionPaused(engine);
    }
    if (type & BWorldLightSet::TYPE) {
        return IsLightMotionPaused(engine);
    }
    return IsModelMotionPaused(engine);
}
