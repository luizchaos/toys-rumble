#ifndef REVOLUTION_HBM_HBMREMOTESPK_H
#define REVOLUTION_HBM_HBMREMOTESPK_H

#include "revolution/arc.h"
#include "revolution/os.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSTime.h"
#include "revolution/wenc.h"
#include "revolution/wpad.h"
#include "types.h"

namespace homebutton {

// Plays sounds in the speakers of the controllers
class RemoteSpk {
private:
    struct Speaker {
        OSAlarm alarm; // To try again when the controller is busy
        WENCState encoder;
        const s16* samples; // The ones not sent yet, or NULL
        int size;
        int sound;
        bool isFirst;
        s8 volume;
        s8 failures; // One after the other
        u16 padding;
        bool isReady;
    };

    static RemoteSpk* sInstance;

    Speaker speakers_[WPAD_MAX_CONTROLLERS];
    OSAlarm alarm_;
    ARCHandle archive_;
    bool isAvailable_;

public:
    explicit RemoteSpk(void* archive);
    virtual ~RemoteSpk();

    static void SetInstance(RemoteSpk* instance);
    static RemoteSpk* GetInstance();

    bool isPlayReady(s32 channel) const;
    bool isPlaying(s32 channel) const;
    bool isPlayingId(s32 channel, int sound) const;

    void GetPCMFromSeID(int sound, s16*& samples, int& size);
    void ClearPcm();

    void Start();
    void Stop();
    void Connect(s32 channel);
    void Play(s32 channel, int sound, s8 volume); // The volume goes from 0 to 10

private:
    static void UpdateSpeaker(OSAlarm* alarm, OSContext* context);
    static void SpeakerOnCallback(s32 channel, s32 result);
    static void DelaySpeakerOnCallback(OSAlarm* alarm, OSContext* context);
    static void SpeakerPlayCallback(s32 channel, s32 result);
    static void DelaySpeakerPlayCallback(OSAlarm* alarm, OSContext* context);
};

} // namespace homebutton

#endif
