#include "game/input/Pad.h"

#include "game/core/Math.h"
#include "game/core/Memory.h"
#include "game/core/NResetMgr.h"
#include "nw4r/snd.h"
#include "revolution/os/OSAlarm.h"
#include "revolution/os/OSInterrupt.h"
#include "revolution/os/OSTime.h"
#include "revolution/vi.h"
#include <algorithm>
#include <memory>
#include <string.h>

#define CHANNEL_COUNT 4
#define SAMPLE_COUNT 60

// In frames
#define REPEAT_DELAY 20
#define REPEAT_INTERVAL 4
#define SHAKE_FRAMES 6

#define STICK_THRESHOLD 0.5f
#define NO_EXTENSION 0xFD // WPAD_DEV_NOT_FOUND

#define SECONDS_TO_TICKS(seconds) ((OSTime)((seconds) * (float)OS_TIMER_CLOCK))

namespace {

class Uncopyable {
protected:
    Uncopyable() {}
    ~Uncopyable() {}

private:
    Uncopyable(const Uncopyable&);
    Uncopyable& operator=(const Uncopyable&);
};

class CDisableInterrupts : private Uncopyable {
public:
    CDisableInterrupts() : mEnabled(OSDisableInterrupts()) {}
    ~CDisableInterrupts() { OSRestoreInterrupts(mEnabled); }

private:
    BOOL mEnabled;
};

// The motor of a controller. An alarm goes from one step to the next.
class BRumble {
    enum State {
        STATE_IDLE,
        STATE_ON,
        STATE_OFF,
        STATE_REST, // After the last step
    };

    // The members come first because the compiler puts the pointer to the virtual functions after them
    bool mEnabled;
    int mDisableCount;

public:
    int channel;

private:
    int mState;
    const RumbleStep* mStep;
    float mRestSeconds;
    OSAlarm mAlarm;
    OSTime mTimerStart;

public:
    BRumble() : mEnabled(true), mDisableCount(0), channel(0), mState(STATE_IDLE), mStep(NULL), mRestSeconds(0.2f) {
        memset(&mAlarm, 0, sizeof(mAlarm));
        OSCreateAlarm(&mAlarm);
        OSSetAlarmUserData(&mAlarm, this);
    }
    virtual ~BRumble() {}

    virtual bool CanRumble() const;
    virtual void StartMotor() = 0;
    virtual void StopMotor() = 0;
    virtual void BrakeMotor() = 0;

    void Start(const RumbleStep* steps);
    void Stop();
    void Shutdown();
    void Disable();
    void Enable();
    void SetEnabled(bool enabled);

private:
    static void AlarmHandler(OSAlarm* alarm, OSContext* context);

    void SetTimer(float seconds);
    void Advance();
};

class CWiiRemoteRumble : public BRumble {
public:
    CWiiRemoteRumble() {}
    virtual ~CWiiRemoteRumble() {}

    virtual bool CanRumble() const { return BRumble::CanRumble() && WPADIsMotorEnabled(); }
    virtual void StartMotor() { WPADControlMotor(channel, WPAD_MOTOR_RUMBLE); }
    virtual void StopMotor() { WPADControlMotor(channel, WPAD_MOTOR_STOP); }
    virtual void BrakeMotor() { WPADControlMotor(channel, WPAD_MOTOR_STOP); }
};

class CGCPadRumble : public BRumble {
public:
    CGCPadRumble() {}
    virtual ~CGCPadRumble() {}

    virtual void StartMotor() { PADControlMotor(channel, PAD_MOTOR_RUMBLE); }
    virtual void StopMotor() { PADControlMotor(channel, PAD_MOTOR_STOP); }
    virtual void BrakeMotor() { PADControlMotor(channel, PAD_MOTOR_STOP_HARD); }
};

// How the values of the GameCube sticks are limited to a shape
enum ClampMode {
    CLAMP_DEFAULT,
    CLAMP_OCTAGON,
    CLAMP_OCTAGON_WITHOUT_MARGIN,
    CLAMP_CIRCLE,
    CLAMP_CIRCLE_2,
    CLAMP_CIRCLE_2_WITHOUT_MARGIN,
};

struct PadData {
    PadData();

    OSAlarm alarm;

    // A ring of samples
    int writeIndex;
    int readIndex;
    u32 directions[SAMPLE_COUNT][CHANNEL_COUNT];
    int probeResults[SAMPLE_COUNT][CHANNEL_COUNT];
    u32 extensions[SAMPLE_COUNT][CHANNEL_COUNT];
    KPADStatus wiiSamples[SAMPLE_COUNT][CHANNEL_COUNT];

    Pad::WiiRemote wiiStates[CHANNEL_COUNT];
    Pad::WiiRemote wiiRemotes[CHANNEL_COUNT]; // What the game sees
    CWiiRemoteRumble wiiRumbles[CHANNEL_COUNT];
    u32 idleMasks[CHANNEL_COUNT]; // The buttons that count as use of the controller
    WPADCallback connectCallbacks[CHANNEL_COUNT];
    int wiiRemoteCount;

    PADStatus gameCubeSamples[SAMPLE_COUNT][CHANNEL_COUNT];
    Pad::GameCube gameCubeStates[CHANNEL_COUNT];
    Pad::GameCube gameCubes[CHANNEL_COUNT]; // What the game sees
    CGCPadRumble gameCubeRumbles[CHANNEL_COUNT];

    // The smallest of all the channels
    u32 pointerIdleFrames;
    u32 buttonIdleFrames;
    u32 nunchukIdleFrames;
    u32 idleFrames;

    int clampMode;
    int clampTrigger;
    int resetCallback;
};

std::tr1::shared_ptr<PadData> spData;
int sPointerDisableCounts[CHANNEL_COUNT];
const u32 scChannelBits[CHANNEL_COUNT] = {PAD_CHAN0_BIT, PAD_CHAN1_BIT, PAD_CHAN2_BIT, PAD_CHAN3_BIT};

inline PadData::PadData()
    : writeIndex(0), readIndex(0), wiiRemoteCount(CHANNEL_COUNT), pointerIdleFrames(0), buttonIdleFrames(0),
      nunchukIdleFrames(0), idleFrames(0), clampMode(CLAMP_CIRCLE), clampTrigger(0), resetCallback(0) {
    memset(&alarm, 0, sizeof(alarm));
    memset(wiiSamples, 0, sizeof(wiiSamples));
    memset(wiiStates, 0, sizeof(wiiStates));
    memset(wiiRemotes, 0, sizeof(wiiRemotes));
    memset(connectCallbacks, 0, sizeof(connectCallbacks));
    memset(gameCubeSamples, 0, sizeof(gameCubeSamples));
    memset(gameCubeStates, 0, sizeof(gameCubeStates));
    memset(gameCubes, 0, sizeof(gameCubes));

    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        for (int i = 0; i < SAMPLE_COUNT; i++) {
            directions[i][channel] = 0;
            probeResults[i][channel] = WPAD_ERR_NO_CONTROLLER;
            extensions[i][channel] = NO_EXTENSION;
            wiiSamples[i][channel].wpad_err = WPAD_ERR_NO_CONTROLLER;
        }
        wiiRemotes[channel].wpad_err = WPAD_ERR_NO_CONTROLLER;
        wiiRemotes[channel].probeResult = WPAD_ERR_NO_CONTROLLER;
        wiiRemotes[channel].extension = NO_EXTENSION;
        idleMasks[channel] = ~0u;
        wiiRumbles[channel].channel = channel;
    }

    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        gameCubeRumbles[channel].channel = channel;
    }
}

inline void BRumble::SetTimer(float seconds) {
    OSTime ticks = SECONDS_TO_TICKS(seconds);
    mTimerStart = OSGetTime();
    OSSetAlarm(&mAlarm, ticks, AlarmHandler);
}

inline void BRumble::Advance() {
    switch (mState) {
        case STATE_REST:
            mState = STATE_IDLE;
        case STATE_IDLE:
            if (mStep != NULL) {
                mState = STATE_ON;
                StartMotor();
                SetTimer(0.001f * (float)(u32)mStep->onTime);
            }
            break;
        case STATE_ON:
            if (mStep->stopHard) {
                BrakeMotor();
            } else {
                StopMotor();
            }
            if (mStep->offTime == 0) {
                mState = STATE_REST;
                mStep = NULL;
                SetTimer(mRestSeconds);
            } else {
                mState = STATE_OFF;
                SetTimer(0.001f * (float)(u32)mStep->offTime);
            }
            break;
        case STATE_OFF:
            mStep++;
            mState = STATE_ON;
            StartMotor();
            SetTimer(0.001f * (float)(u32)mStep->onTime);
            break;
    }
}

inline void BRumble::Stop() {
    CDisableInterrupts disable;

    mStep = NULL;
    switch (mState) {
        case STATE_ON:
            BrakeMotor();
            OSCancelAlarm(&mAlarm);
            if (0.0f < mRestSeconds) {
                mState = STATE_REST;
                SetTimer(mRestSeconds);
            } else {
                mState = STATE_IDLE;
            }
            break;
        case STATE_OFF: {
            OSCancelAlarm(&mAlarm);
            OSTime elapsed = OSGetTime() - mTimerStart;
            OSTime rest = SECONDS_TO_TICKS(mRestSeconds);
            if (elapsed < rest) {
                mState = STATE_REST;
                mTimerStart = OSGetTime();
                OSSetAlarm(&mAlarm, rest - elapsed, AlarmHandler);
            } else {
                mState = STATE_IDLE;
            }
            break;
        }
    }
}

inline void BRumble::Start(const RumbleStep* steps) {
    CDisableInterrupts disable;

    Stop();
    if (CanRumble()) {
        mStep = steps;
        if (mState == STATE_IDLE) {
            Advance();
        }
    }
}

inline void BRumble::Shutdown() {
    CDisableInterrupts disable;

    switch (mState) {
        case STATE_ON:
            BrakeMotor();
        case STATE_OFF:
        case STATE_REST:
            OSCancelAlarm(&mAlarm);
            break;
    }
    mState = STATE_IDLE;
    mStep = NULL;
}

inline void BRumble::Disable() {
    mDisableCount++;
    if (!CanRumble()) {
        Stop();
    }
}

inline void BRumble::Enable() {
    mDisableCount--;
    if (!CanRumble()) {
        Stop();
    }
}

inline void BRumble::SetEnabled(bool enabled) {
    if (mEnabled != enabled) {
        mEnabled = enabled;
        if (!CanRumble()) {
            Stop();
        }
    }
}

} // namespace

static inline bool HasData(const KPADStatus* sample) {
    return sample != NULL && (sample->wpad_err == WPAD_ERR_NONE || sample->wpad_err == WPAD_ERR_CORRUPTED);
}

static inline bool HasNunchuk(const KPADStatus* sample) {
    return sample != NULL && sample->wpad_err == WPAD_ERR_NONE && sample->dev_type == WPAD_DEV_FREESTYLE;
}

static inline bool HasPointer(const KPADStatus* sample) {
    return HasData(sample) && sample->dpd_valid_fg > 0;
}

namespace Pad {

// Same rules as BController::SetHeld
inline void WiiRemote::SetHeld(u32 held) {
    allPressed = held & (allHeld ^ held);
    allReleased = allHeld & (allHeld ^ held);
    allHeld = held;

    if (allPressed != 0) {
        repeatButtons = allPressed;
        allRepeated = 0;
        repeatFrames = REPEAT_DELAY;
    } else if (repeatButtons != 0) {
        if (held & repeatButtons) {
            if (--repeatFrames == 0) {
                repeatFrames = REPEAT_INTERVAL;
                allRepeated = repeatButtons;
            } else {
                allRepeated = 0;
            }
        } else {
            repeatButtons = 0;
            allRepeated = 0;
        }
    }
}

inline void GameCube::SetHeld(u32 newHeld) {
    pressed = newHeld & (held ^ newHeld);
    released = held & (held ^ newHeld);
    held = newHeld;

    if (pressed != 0) {
        repeatButtons = pressed;
        repeated = 0;
        repeatFrames = REPEAT_DELAY;
    } else if (repeatButtons != 0) {
        if (newHeld & repeatButtons) {
            if (--repeatFrames == 0) {
                repeatFrames = REPEAT_INTERVAL;
                repeated = repeatButtons;
            } else {
                repeated = 0;
            }
        } else {
            repeatButtons = 0;
            repeated = 0;
        }
    }
}

// Directions of a strong movement
#define DIRECTION_Y_PLUS 0x1
#define DIRECTION_Y_MINUS 0x2
#define DIRECTION_X_PLUS 0x4
#define DIRECTION_X_MINUS 0x8

static inline u32 GetDirection(const KPADStatus& sample) {
    if (sample.wpad_err != WPAD_ERR_NONE && sample.wpad_err != WPAD_ERR_CORRUPTED) {
        return 0;
    } else {
        u32 direction;
        direction = 0;

        // At rest, Y already measures -1 because of gravity
        if (1.5f < sample.acc.y) {
            direction |= DIRECTION_Y_PLUS;
        } else if (sample.acc.y < -2.5f) {
            direction |= DIRECTION_Y_MINUS;
        }
        if (2.0f < sample.acc.x) {
            direction |= DIRECTION_X_PLUS;
        } else if (sample.acc.x < -2.0f) {
            direction |= DIRECTION_X_MINUS;
        }
        return direction;
    }
}

void* AllocMemory(u32 size) {
    return Memory::AllocFromMEM2(size);
}

u8 FreeMemory(void* memory) {
    Memory::Free(memory);
    return TRUE;
}

void OnSpeakerSetup(s32 channel, s32 result) {}

void OnSpeakerShutdown(s32 channel, s32 result) {}

void OnConnect(s32 channel, s32 result) {
    using nw4r::snd::SoundSystem;
    using nw4r::snd::detail::RemoteSpeakerManager;

    if (result == WPAD_ERR_NONE) {
        if (channel >= spData->wiiRemoteCount) {
            WPADDisconnect(channel);
        } else {
            if (SoundSystem::IsInitializedSoundSystem()) {
                RemoteSpeakerManager::GetInstance().GetRemoteSpeaker(channel).Setup(OnSpeakerSetup);
            }
            if (sPointerDisableCounts[channel] > 0) {
                KPADDisableDPD(channel);
            }
            if (spData->connectCallbacks[channel] != NULL) {
                spData->connectCallbacks[channel](channel, result);
            }
        }
    } else if (result == WPAD_ERR_NO_CONTROLLER) {
        if (spData->connectCallbacks[channel] != NULL) {
            spData->connectCallbacks[channel](channel, result);
        }
        if (SoundSystem::IsInitializedSoundSystem()) {
            RemoteSpeakerManager::GetInstance().GetRemoteSpeaker(channel).Shutdown(OnSpeakerShutdown);
        }
    }
}

void ClampGameCube(PADStatus* status) {
    switch (spData->clampMode) {
        default:
            PADClamp(status);
            break;
        case CLAMP_OCTAGON:
            PADClamp2(status, PAD_CLAMP_OCTA_WITH_MARGIN);
            PADClampTrigger(status, spData->clampTrigger);
            break;
        case CLAMP_OCTAGON_WITHOUT_MARGIN:
            PADClamp2(status, PAD_CLAMP_OCTA_WITHOUT_MARGIN);
            PADClampTrigger(status, spData->clampTrigger);
            break;
        case CLAMP_CIRCLE:
            PADClampCircle(status);
            break;
        case CLAMP_CIRCLE_2:
            PADClampCircle2(status, PAD_CLAMP_CIRCLE_WITH_MARGIN);
            PADClampTrigger(status, spData->clampTrigger);
            break;
        case CLAMP_CIRCLE_2_WITHOUT_MARGIN:
            PADClampCircle2(status, PAD_CLAMP_CIRCLE_WITHOUT_MARGIN);
            PADClampTrigger(status, spData->clampTrigger);
            break;
    }
}

void Sample(OSAlarm* alarm, OSContext* context) {
    CDisableInterrupts disable;

    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        spData->probeResults[spData->writeIndex][channel] =
            WPADProbe(channel, &spData->extensions[spData->writeIndex][channel]);

        KPADStatus* sample = &spData->wiiSamples[spData->writeIndex][channel];
        if (KPADRead(channel, sample, 1) <= 0) {
            *sample = spData->wiiSamples[(spData->writeIndex + SAMPLE_COUNT - 1) % SAMPLE_COUNT][channel];
        }
    }

    PADStatus* samples = spData->gameCubeSamples[spData->writeIndex];
    PADRead(samples);
    ClampGameCube(samples);

    u32 missing = 0;
    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        if (samples[channel].err == PAD_ERR_NO_CONTROLLER) {
            missing |= scChannelBits[channel];
        }
    }
    if (missing != 0) {
        PADReset(missing);
    }

    // When the ring is full, the oldest sample is lost
    spData->writeIndex = (spData->writeIndex + 1) % SAMPLE_COUNT;
    if (spData->readIndex == spData->writeIndex) {
        spData->readIndex = (spData->readIndex + 1) % SAMPLE_COUNT;
    }
}

u32 GetShake(int channel) {
    int index = spData->readIndex;
    u32 direction = GetDirection(spData->wiiSamples[index][channel]);
    spData->directions[index][channel] = direction;

    int shake = 0;
    int previousIndex = spData->readIndex;
    for (int i = 0; i < SHAKE_FRAMES; i++) {
        if (previousIndex == spData->writeIndex) {
            break;
        }
        previousIndex = (previousIndex + SAMPLE_COUNT - 1) % SAMPLE_COUNT;

        int previous = spData->directions[previousIndex][channel];
        if ((previous & DIRECTION_Y_PLUS) && (direction & DIRECTION_Y_MINUS)) {
            shake |= SHAKE_DOWN;
        }
        if ((previous & DIRECTION_Y_MINUS) && (direction & DIRECTION_Y_PLUS)) {
            shake |= SHAKE_UP;
        }
        if ((previous & DIRECTION_X_PLUS) && (direction & DIRECTION_X_MINUS)) {
            shake |= SHAKE_RIGHT;
        }
        if ((previous & DIRECTION_X_MINUS) && (direction & DIRECTION_X_PLUS)) {
            shake |= SHAKE_LEFT;
        }
    }
    return shake;
}

void WiiRemote::Update(const KPADStatus* sample, u32 idleMask) {
    static_cast<KPADStatus&>(*this) = *sample;

    u32 held = 0;
    idleFrames++;
    if (HasData(sample)) {
        held = hold;
        if (idleMask & (trig | hold)) {
            idleFrames = 0;
        }
    }

    nunchukIdleFrames++;
    if (HasNunchuk(sample)) {
        if (sample->ex_status.fs.stick.x < -STICK_THRESHOLD) {
            held |= PAD_STICK_LEFT;
        } else if (STICK_THRESHOLD < sample->ex_status.fs.stick.x) {
            held |= PAD_STICK_RIGHT;
        }
        if (sample->ex_status.fs.stick.y < -STICK_THRESHOLD) {
            held |= PAD_STICK_DOWN;
        } else if (STICK_THRESHOLD < sample->ex_status.fs.stick.y) {
            held |= PAD_STICK_UP;
        }
        if (0.0f != sample->ex_status.fs.stick.x || 0.0f != sample->ex_status.fs.stick.y) {
            nunchukIdleFrames = 0;
        }
    }

    SetHeld(held);
    repeat = allRepeated & 0xFFFF;

    if (HasPointer(sample)) {
        float x = sample->pos.x - stillPosition.x;
        float y = sample->pos.y - stillPosition.y;
        if (x * x + y * y < 0.00007971939339768142f) {
            pointerIdleFrames++;
        } else {
            pointerIdleFrames = 0;
            stillPosition = sample->pos;
        }
    } else {
        pointerIdleFrames++;
    }
}

static inline float ToUnit(float value, float range) {
    return Min(Max(-1.0f, value / range), 1.0f);
}

void GameCube::Update(const PADStatus* sample) {
    if (sample->err != PAD_ERR_TRANSFER) {
        // The largest values that the clamp functions leave
        float triggerRange = spData->clampTrigger == PAD_CLAMP_TRIGGER_WITHOUT_MARGIN ? 180.0f : 150.0f;
        float stickRange;
        float substickRange;
        switch (spData->clampMode) {
            default:
                stickRange = 72.0f;
                substickRange = 59.0f;
                triggerRange = 150.0f;
                break;
            case CLAMP_OCTAGON:
                stickRange = 72.0f;
                substickRange = 59.0f;
                break;
            case CLAMP_OCTAGON_WITHOUT_MARGIN:
                stickRange = 87.0f;
                substickRange = 74.0f;
                break;
            case CLAMP_CIRCLE:
                stickRange = 56.0f;
                substickRange = 44.0f;
                triggerRange = 150.0f;
                break;
            case CLAMP_CIRCLE_2:
                stickRange = 62.0f;
                substickRange = 50.0f;
                break;
            case CLAMP_CIRCLE_2_WITHOUT_MARGIN:
                stickRange = 80.0f;
                substickRange = 68.0f;
                break;
        }

        stick.x = ToUnit(sample->stickX, stickRange);
        stick.y = ToUnit(sample->stickY, stickRange);
        substick.x = ToUnit(sample->substickX, substickRange);
        substick.y = ToUnit(sample->substickY, substickRange);
        leftTrigger = ToUnit((u32)sample->triggerLeft, triggerRange);
        rightTrigger = ToUnit((u32)sample->triggerRight, triggerRange);

        u32 newHeld = sample->button;
        if (stick.x < -STICK_THRESHOLD) {
            newHeld |= PAD_STICK_LEFT;
        }
        if (stick.x > STICK_THRESHOLD) {
            newHeld |= PAD_STICK_RIGHT;
        }
        if (stick.y < -STICK_THRESHOLD) {
            newHeld |= PAD_STICK_DOWN;
        }
        if (stick.y > STICK_THRESHOLD) {
            newHeld |= PAD_STICK_UP;
        }
        if (substick.x < -STICK_THRESHOLD) {
            newHeld |= PAD_SUBSTICK_LEFT;
        }
        if (substick.x > STICK_THRESHOLD) {
            newHeld |= PAD_SUBSTICK_RIGHT;
        }
        if (substick.y < -STICK_THRESHOLD) {
            newHeld |= PAD_SUBSTICK_DOWN;
        }
        if (substick.y > STICK_THRESHOLD) {
            newHeld |= PAD_SUBSTICK_UP;
        }
        SetHeld(newHeld);

        stickChangeX = sample->stickX - stickX;
        stickChangeY = sample->stickY - stickY;
        substickChangeX = sample->substickX - substickX;
        substickChangeY = sample->substickY - substickY;
        static_cast<PADStatus&>(*this) = *sample;
    } else {
        released = 0;
        pressed = 0;
        repeatButtons = 0;
        repeated = 0;
        stickChangeY = 0;
        stickChangeX = 0;
        substickChangeY = 0;
        substickChangeX = 0;
        stick.x = 0.0f;
        stick.y = 0.0f;
        substick.x = 0.0f;
        substick.y = 0.0f;
        leftTrigger = 0.0f;
        rightTrigger = 0.0f;
    }
}

void Shutdown() {
    OSCancelAlarm(&spData->alarm);
    for (int i = 0; i < CHANNEL_COUNT; i++) {
        spData->wiiRumbles[i].Shutdown();
    }
    for (int i = 0; i < CHANNEL_COUNT; i++) {
        spData->gameCubeRumbles[i].Shutdown();
    }
}

OSTime GetSampleInterval() {
    u32 format = VIGetTvFormat();
    switch (format) {
        default:
            return (OSTime)((1.001 / 60.0) * (double)OS_TIMER_CLOCK);
        case VI_PAL:
        case VI_DEBUG_PAL:
            return (OSTime)((1.0 / 60.0) * (double)OS_TIMER_CLOCK);
    }
}

void Init(OSTime sampleInterval, int wiiRemoteCount) {
    PADInit();
    WPADRegisterAllocator(AllocMemory, FreeMemory);
    KPADInit();

    spData.reset(new PadData);
    spData->wiiRemoteCount = wiiRemoteCount;

    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        KPADSetPosParam(channel, 0.02f, 0.6f);
        KPADSetHoriParam(channel, 0.02f, 0.6f);
        KPADSetDistParam(channel, 0.02f, 0.6f);
        KPADSetAccParam(channel, 0.0f, 1.0f);
        KPADEnableAimingMode(channel);
        KPADSetConnectCallback(channel, OnConnect);
    }

    OSCreateAlarm(&spData->alarm);
    OSTime start = OSGetTime() + sampleInterval;
    OSSetPeriodicAlarm(&spData->alarm, start, sampleInterval, Sample);

    spData->resetCallback = NResetMgr::AddCallback(Shutdown, 0);
}

void SetDelay(int samples) {
    CDisableInterrupts disable;

    int available = (spData->writeIndex - spData->readIndex + SAMPLE_COUNT) % SAMPLE_COUNT;
    if (available < samples) {
        samples = available;
    }
    spData->readIndex = (spData->writeIndex - samples + SAMPLE_COUNT) % SAMPLE_COUNT;
}

void Update() {
    CDisableInterrupts disable;

    if ((spData->writeIndex - spData->readIndex + SAMPLE_COUNT) % SAMPLE_COUNT == 0) {
        // No new sample: nothing moves, but the held buttons and the positions stay
        for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
            spData->wiiRemotes[channel].trig = 0;
            spData->wiiRemotes[channel].release = 0;
            spData->wiiRemotes[channel].acc_speed = 0.0f;
            spData->wiiRemotes[channel].vec.x = 0.0f;
            spData->wiiRemotes[channel].vec.y = 0.0f;
            spData->wiiRemotes[channel].speed = 0.0f;
            spData->wiiRemotes[channel].hori_speed = 0.0f;
            spData->wiiRemotes[channel].dist_vec = 0.0f;
            spData->wiiRemotes[channel].dist_speed = 0.0f;
            spData->wiiRemotes[channel].repeat = 0;
            spData->wiiRemotes[channel].allPressed = 0;
            spData->wiiRemotes[channel].allReleased = 0;
            spData->wiiRemotes[channel].allRepeated = 0;
            spData->wiiRemotes[channel].repeatButtons = 0;
            spData->wiiRemotes[channel].repeatFrames = 0;
            spData->wiiRemotes[channel].readState = 0;
            spData->wiiRemotes[channel].stillPosition.x = 0.0f;
            spData->wiiRemotes[channel].stillPosition.y = 0.0f;
            spData->wiiRemotes[channel].pointerIdleFrames = 0;
            spData->wiiRemotes[channel].idleFrames = 0;
            spData->wiiRemotes[channel].nunchukIdleFrames = 0;
            spData->wiiRemotes[channel].shake = 0;
            spData->wiiRemotes[channel].shakePressed = 0;
            spData->wiiRemotes[channel].probeResult = WPAD_ERR_NO_CONTROLLER;
            spData->wiiRemotes[channel].extension = NO_EXTENSION;
        }
        memset(spData->gameCubes, 0, sizeof(spData->gameCubes));
        memset(spData->gameCubeStates, 0, sizeof(spData->gameCubeStates));
    } else {
        for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
            WiiRemote& remote = spData->wiiStates[channel];
            remote.Update(&spData->wiiSamples[spData->readIndex][channel], spData->idleMasks[channel]);

            u32 previousShake = remote.shake;
            remote.shake = GetShake(channel);
            remote.shakePressed = remote.shake & (previousShake ^ remote.shake);
            remote.probeResult = spData->probeResults[spData->readIndex][channel];
            remote.extension = spData->extensions[spData->readIndex][channel];
            spData->wiiRemotes[channel] = remote;
        }
        for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
            spData->gameCubeStates[channel].Update(&spData->gameCubeSamples[spData->readIndex][channel]);
            spData->gameCubes[channel] = spData->gameCubeStates[channel];
        }
        spData->readIndex = (spData->readIndex + 1) % SAMPLE_COUNT;
    }

    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        const WiiRemote& remote = spData->wiiStates[channel];
        if (channel == 0) {
            spData->pointerIdleFrames = remote.pointerIdleFrames;
            spData->buttonIdleFrames = remote.idleFrames;
            spData->nunchukIdleFrames = remote.nunchukIdleFrames;
            spData->idleFrames = spData->pointerIdleFrames;
        } else {
            spData->pointerIdleFrames = std::min(spData->pointerIdleFrames, remote.pointerIdleFrames);
            spData->buttonIdleFrames = std::min(spData->buttonIdleFrames, remote.idleFrames);
            spData->nunchukIdleFrames = std::min(spData->nunchukIdleFrames, remote.nunchukIdleFrames);
            spData->idleFrames = std::min(spData->idleFrames, spData->pointerIdleFrames);
        }
        spData->idleFrames = std::min(spData->idleFrames, spData->buttonIdleFrames);
        spData->idleFrames = std::min(spData->idleFrames, spData->nunchukIdleFrames);
    }
}

WiiRemote* GetWiiRemote(int channel) {
    return &spData->wiiRemotes[channel];
}

int ProbeWiiRemote(int channel, u32* extension) {
    WiiRemote& remote = spData->wiiRemotes[channel];
    if (extension != NULL) {
        *extension = remote.extension;
    }
    return remote.probeResult;
}

GameCube* GetGameCube(int channel) {
    return &spData->gameCubes[channel];
}

void StartWiiRumble(int channel, const RumbleStep* steps) {
    spData->wiiRumbles[channel].Start(steps);
}

} // namespace Pad

void BRumble::AlarmHandler(OSAlarm* alarm, OSContext* context) {
    CDisableInterrupts disable;

    BRumble* rumble = static_cast<BRumble*>(OSGetAlarmUserData(alarm));
    rumble->Advance();
}

bool BRumble::CanRumble() const {
    return mEnabled && mDisableCount == 0;
}

namespace Pad {

void StopWiiRumble(int channel) {
    spData->wiiRumbles[channel].Stop();
}

void StartGameCubeRumble(int channel, const RumbleStep* steps) {
    spData->gameCubeRumbles[channel].Start(steps);
}

void StopGameCubeRumble(int channel) {
    spData->gameCubeRumbles[channel].Stop();
}

void EnableGameCubeRumble(bool enabled) {
    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        spData->gameCubeRumbles[channel].SetEnabled(enabled);
    }
}

} // namespace Pad

CDisablePadRumble::CDisablePadRumble() {
    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        spData->wiiRumbles[channel].Disable();
    }
    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        spData->gameCubeRumbles[channel].Disable();
    }
}

CDisablePadRumble::~CDisablePadRumble() {
    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        spData->wiiRumbles[channel].Enable();
    }
    for (int channel = 0; channel < CHANNEL_COUNT; channel++) {
        spData->gameCubeRumbles[channel].Enable();
    }
}

namespace Pad {

void SetConnectCallback(int channel, WPADCallback callback) {
    spData->connectCallbacks[channel] = callback;
}

} // namespace Pad
