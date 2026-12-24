#ifndef NW4R_SND_H
#define NW4R_SND_H

#include "revolution/wpad.h"

namespace nw4r {
namespace snd {

class SoundSystem {
public:
    static bool IsInitializedSoundSystem();
};

// The speaker of a Wii Remote
class RemoteSpeaker {
public:
    bool Setup(WPADCallback callback);
    void Shutdown(WPADCallback callback);
};

namespace detail {

class RemoteSpeakerManager {
public:
    static RemoteSpeakerManager& GetInstance();

    RemoteSpeaker& GetRemoteSpeaker(int channel);
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
