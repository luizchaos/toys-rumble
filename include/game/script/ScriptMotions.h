#ifndef GAME_SCRIPT_SCRIPTMOTIONS_H
#define GAME_SCRIPT_SCRIPTMOTIONS_H

#include "game/script/NPpuVM.h"

// The functions that the scripts use for the motions of each class

// CPii
int PlayToyMotion(NPpu::CEngine* engine);
int PlayToyMotionAt(NPpu::CEngine* engine);
int PlayToyMotionFor(NPpu::CEngine* engine);
int PlayNextToyMotion(NPpu::CEngine* engine);
int PlayNextToyMotionAt(NPpu::CEngine* engine);
int PlayNextToyMotionFor(NPpu::CEngine* engine);
int EnqueueToyMotion(NPpu::CEngine* engine);
int EnqueueToyMotionAt(NPpu::CEngine* engine);
int EnqueueToyMotionFor(NPpu::CEngine* engine);
int GetToyMotionLength(NPpu::CEngine* engine);

// BWorldCamera
int PlayCameraMotion(NPpu::CEngine* engine);
int PlayCameraMotionAt(NPpu::CEngine* engine);
int RequestCameraMotion(NPpu::CEngine* engine);
int RequestCameraMotionAt(NPpu::CEngine* engine);
int RequestNextCameraMotion(NPpu::CEngine* engine);
int RequestNextCameraMotionAt(NPpu::CEngine* engine);
int GetCameraMotionLength(NPpu::CEngine* engine);
int PauseCameraMotions(NPpu::CEngine* engine);
int ResumeCameraMotions(NPpu::CEngine* engine);
int StopCameraMotions(NPpu::CEngine* engine);
int GetCameraMotionID(NPpu::CEngine* engine);
int IsCameraMotionStarted(NPpu::CEngine* engine);
int IsCameraMotionPlaying(NPpu::CEngine* engine);
int IsCameraMotionInFirstLoop(NPpu::CEngine* engine);
int IsCameraMotionOver(NPpu::CEngine* engine);
int HasCameraMotionEnded(NPpu::CEngine* engine);
int GetCameraMotionFrame(NPpu::CEngine* engine);
int GetCameraMotionFrameCount(NPpu::CEngine* engine);
int GetCameraMotionLoopCount(NPpu::CEngine* engine);
int GetCameraMotionSpeed(NPpu::CEngine* engine);
int PauseCameraMotion(NPpu::CEngine* engine);
int ResumeCameraMotion(NPpu::CEngine* engine);
int IsCameraMotionPaused(NPpu::CEngine* engine);

// CNullObj
int PlayNullMotion(NPpu::CEngine* engine);
int PlayNullMotionAt(NPpu::CEngine* engine);
int RequestNullMotion(NPpu::CEngine* engine);
int RequestNullMotionAt(NPpu::CEngine* engine);
int RequestNextNullMotion(NPpu::CEngine* engine);
int RequestNextNullMotionAt(NPpu::CEngine* engine);
int GetNullMotionLength(NPpu::CEngine* engine);
int PauseNullMotions(NPpu::CEngine* engine);
int ResumeNullMotions(NPpu::CEngine* engine);
int StopNullMotions(NPpu::CEngine* engine);
int GetNullMotionID(NPpu::CEngine* engine);
int IsNullMotionStarted(NPpu::CEngine* engine);
int IsNullMotionPlaying(NPpu::CEngine* engine);
int IsNullMotionInFirstLoop(NPpu::CEngine* engine);
int IsNullMotionOver(NPpu::CEngine* engine);
int HasNullMotionEnded(NPpu::CEngine* engine);
int GetNullMotionFrame(NPpu::CEngine* engine);
int GetNullMotionFrameCount(NPpu::CEngine* engine);
int GetNullMotionLoopCount(NPpu::CEngine* engine);
int GetNullMotionSpeed(NPpu::CEngine* engine);
int PauseNullMotion(NPpu::CEngine* engine);
int ResumeNullMotion(NPpu::CEngine* engine);
int IsNullMotionPaused(NPpu::CEngine* engine);

// BWorldLightSet
int PlayLightMotion(NPpu::CEngine* engine);
int PlayLightMotionAt(NPpu::CEngine* engine);
int RequestLightMotion(NPpu::CEngine* engine);
int RequestLightMotionAt(NPpu::CEngine* engine);
int RequestNextLightMotion(NPpu::CEngine* engine);
int RequestNextLightMotionAt(NPpu::CEngine* engine);
int GetLightMotionLength(NPpu::CEngine* engine);
int PauseLightMotions(NPpu::CEngine* engine);
int ResumeLightMotions(NPpu::CEngine* engine);
int StopLightMotions(NPpu::CEngine* engine);
int GetLightMotionID(NPpu::CEngine* engine);
int IsLightMotionStarted(NPpu::CEngine* engine);
int IsLightMotionPlaying(NPpu::CEngine* engine);
int IsLightMotionInFirstLoop(NPpu::CEngine* engine);
int IsLightMotionOver(NPpu::CEngine* engine);
int HasLightMotionEnded(NPpu::CEngine* engine);
int GetLightMotionFrame(NPpu::CEngine* engine);
int GetLightMotionFrameCount(NPpu::CEngine* engine);
int GetLightMotionLoopCount(NPpu::CEngine* engine);
int GetLightMotionSpeed(NPpu::CEngine* engine);
int PauseLightMotion(NPpu::CEngine* engine);
int ResumeLightMotion(NPpu::CEngine* engine);
int IsLightMotionPaused(NPpu::CEngine* engine);

// BModelObj
int PlayModelMotion(NPpu::CEngine* engine);
int PlayModelMotionAt(NPpu::CEngine* engine);
int PlayModelMotionFor(NPpu::CEngine* engine);
int PlayNextModelMotion(NPpu::CEngine* engine);
int PlayNextModelMotionAt(NPpu::CEngine* engine);
int PlayNextModelMotionFor(NPpu::CEngine* engine);
int EnqueueModelMotion(NPpu::CEngine* engine);
int EnqueueModelMotionAt(NPpu::CEngine* engine);
int EnqueueModelMotionFor(NPpu::CEngine* engine);
int GetModelMotionLength(NPpu::CEngine* engine);
int PauseModelMotions(NPpu::CEngine* engine);
int ResumeModelMotions(NPpu::CEngine* engine);
int StopModelMotions(NPpu::CEngine* engine);
int GetModelMotionID(NPpu::CEngine* engine);
int IsModelMotionStarted(NPpu::CEngine* engine);
int IsModelMotionPlaying(NPpu::CEngine* engine);
int IsModelMotionInFirstLoop(NPpu::CEngine* engine);
int IsModelMotionOver(NPpu::CEngine* engine);
int HasModelMotionEnded(NPpu::CEngine* engine);
int GetModelMotionFrame(NPpu::CEngine* engine);
int GetModelMotionFrameCount(NPpu::CEngine* engine);
int GetModelMotionLoopCount(NPpu::CEngine* engine);
int GetModelMotionSpeed(NPpu::CEngine* engine);
int PauseModelMotion(NPpu::CEngine* engine);
int ResumeModelMotion(NPpu::CEngine* engine);
int IsModelMotionPaused(NPpu::CEngine* engine);

#endif
