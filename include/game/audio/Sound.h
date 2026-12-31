#ifndef GAME_AUDIO_SOUND_H
#define GAME_AUDIO_SOUND_H

#include "nw4r/snd.h"

// The sounds of the game. The IDs are those of the sound archive, and the times are in seconds.

#define SOUND_DEFAULT_FADE_TIME -1.0f

// The sizes are of the memory for each effect. With 0, the effect uses what it asks for.
void InitSound(u32 reverbSize, u32 chorusSize, u32 delaySize);
void ShutdownSound();
void UpdateSound();
void LoadSoundArchive(const char* path);

// Music. The old one stays paused, and with `resume` it goes on from the same point.
void PlayBGM(u32 id, float fadeTime, bool resume);
// With the usual time. The second one does not start again the music that already plays.
void ChangeBGM(u32 id);
void ContinueBGM(u32 id);
void ResumeBGM(u32 id, float fadeTime);
void StopBGM(float fadeTime);
void SetBGMVolume(float volume, float fadeTime);
u32 GetBGMId();

// Each music has its effects, like a reverb
void ClearSoundEffects();
void RestoreSoundEffects();

// Sound effects. Without `handle`, the sound uses one that all share. `source` is an actor, for the 3D sounds.
void PlaySE(u32 id, nw4r::snd::SoundHandle* handle = NULL, nw4r::snd::SoundStartable* source = NULL);
void StopSE(nw4r::snd::SoundHandle* handle, nw4r::snd::SoundActor* actor, float fadeTime);

nw4r::snd::SoundArchivePlayer& GetSoundArchivePlayer();
nw4r::snd::Sound3DManager& GetSound3DManager();
nw4r::snd::Sound3DListener& GetSound3DListener();
nw4r::snd::FxReverbStd& GetFxReverb();
nw4r::snd::FxDelay& GetFxDelay();
nw4r::snd::FxChorus& GetFxChorus();

#endif
