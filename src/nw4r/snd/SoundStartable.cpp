#include "nw4r/snd.h"

namespace nw4r {
namespace snd {

SoundStartable::StartResult SoundStartable::detail_StartSound(SoundHandle* handle, u32 id, const StartInfo* info) {
    StartResult result = detail_SetupSound(handle, id, false, info);
    if (result != START_SUCCESS) {
        return result;
    }
    handle->StartPrepared();
    return START_SUCCESS;
}

SoundStartable::StartResult SoundStartable::detail_StartSound(SoundHandle* handle, const char* label,
                                                              const StartInfo* info) {
    u32 id = detail_ConvertLabelStringToSoundId(label);
    if (id == detail::BasicSound::INVALID_ID) {
        return START_ERR_INVALID_LABEL_STRING;
    }
    return detail_StartSound(handle, id, info);
}

SoundStartable::StartResult SoundStartable::detail_HoldSound(SoundHandle* handle, u32 id, const StartInfo* info) {
    if (handle->IsAttachedSound() && id == handle->GetId()) {
        handle->detail_GetAttachedSound()->SetAutoStopCounter(1);
        return START_SUCCESS;
    }
    StartResult result = detail_SetupSound(handle, id, true, info);
    if (result != START_SUCCESS) {
        return result;
    }
    handle->StartPrepared();
    handle->detail_GetAttachedSound()->SetAutoStopCounter(1);
    return START_SUCCESS;
}

SoundStartable::StartResult SoundStartable::detail_HoldSound(SoundHandle* handle, const char* label,
                                                             const StartInfo* info) {
    u32 id = detail_ConvertLabelStringToSoundId(label);
    if (id == detail::BasicSound::INVALID_ID) {
        return START_ERR_INVALID_LABEL_STRING;
    }
    return detail_HoldSound(handle, id, info);
}

SoundStartable::StartResult SoundStartable::detail_PrepareSound(SoundHandle* handle, u32 id, const StartInfo* info) {
    return detail_SetupSound(handle, id, false, info);
}

SoundStartable::StartResult SoundStartable::detail_PrepareSound(SoundHandle* handle, const char* label,
                                                                const StartInfo* info) {
    u32 id = detail_ConvertLabelStringToSoundId(label);
    if (id == detail::BasicSound::INVALID_ID) {
        return START_ERR_INVALID_LABEL_STRING;
    }
    return detail_PrepareSound(handle, id, info);
}

} // namespace snd
} // namespace nw4r
