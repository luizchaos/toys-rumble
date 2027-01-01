#include "nw4r/snd_files.h"

namespace nw4r {
namespace snd {
namespace detail {

bool WsdFileReader::IsValidFileHeader(const void* file) {
    const ut::BinaryFileHeader* header = static_cast<const ut::BinaryFileHeader*>(file);
    if (header->signature != WsdFile::SIGNATURE) {
        return false;
    }
    if (header->version < WsdFile::VERSION_MIN) {
        return false;
    }
    if (header->version > WsdFile::VERSION) {
        return false;
    }
    return true;
}

WsdFileReader::WsdFileReader(const void* file) : header_(NULL), data_(NULL), waves_(NULL) {
    if (!IsValidFileHeader(file)) {
        return;
    }
    header_ = static_cast<const WsdFile::Header*>(file);
    if (header_->dataOffset != 0) {
        data_ = static_cast<const WsdFile::DataBlock*>(ut::AddOffset(header_, header_->dataOffset));
    }
    if (header_->waveOffset != 0) {
        waves_ = static_cast<const WsdFile::WaveBlock*>(ut::AddOffset(header_, header_->waveOffset));
    }
}

bool WsdFileReader::ReadWaveSoundInfo(WaveSoundInfo* info, int index) const {
    const WsdFile::Wsd* sound = Util::GetDataRefAddress0(data_->sounds[index], &data_->count);
    const WsdFile::WsdInfo* source = Util::GetDataRefAddress0(sound->info, &data_->count);
    if (header_->header.version >= WsdFile::VERSION_WITH_SENDS) {
        info->pitch = source->pitch;
        info->pan = source->pan;
        info->surroundPan = source->surroundPan;
        info->fxSendA = source->fxSendA;
        info->fxSendB = source->fxSendB;
        info->fxSendC = source->fxSendC;
        info->mainSend = source->mainSend;
    } else if (header_->header.version >= WsdFile::VERSION_WITH_PITCH) {
        info->pitch = source->pitch;
        info->pan = source->pan;
        info->surroundPan = source->surroundPan;
        info->fxSendA = 0;
        info->fxSendB = 0;
        info->fxSendC = 0;
        info->mainSend = 127;
    } else {
        info->pitch = 1.0f;
        info->pan = 64;
        info->surroundPan = 0;
        info->fxSendA = 0;
        info->fxSendB = 0;
        info->fxSendC = 0;
        info->mainSend = 127;
    }
    return true;
}

bool WsdFileReader::ReadWaveSoundNoteInfo(WaveSoundNoteInfo* note, int index, int noteIndex) const {
    const WsdFile::Wsd* sound = Util::GetDataRefAddress0(data_->sounds[index], &data_->count);
    const WsdFile::NoteInfoTable* notes = Util::GetDataRefAddress0(sound->notes, &data_->count);
    const WsdFile::NoteInfo* source = Util::GetDataRefAddress0(notes->items[noteIndex], &data_->count);
    note->waveIndex = source->waveIndex;
    note->attack = source->attack;
    note->hold = source->hold;
    note->decay = source->decay;
    note->sustain = source->sustain;
    note->release = source->release;
    note->originalKey = source->originalKey;
    note->volume = source->volume;
    if (header_->header.version >= WsdFile::VERSION_WITH_PITCH) {
        note->pan = source->pan;
        note->surroundPan = source->surroundPan;
        note->pitch = source->pitch;
    } else {
        note->pan = 64;
        note->surroundPan = 0;
        note->pitch = 1.0f;
    }
    return true;
}

bool WsdFileReader::ReadWaveInfo(int waveIndex, WaveInfo* wave, const void* data) const {
    if (waves_ == NULL) {
        WaveArchiveReader archive(data);
        const WaveFile::FileHeader* file = archive.GetWaveFile(waveIndex);
        if (file == NULL) {
            return false;
        }
        WaveFileReader reader(file);
        return reader.ReadWaveInfo(wave);
    } else {
        const WaveFile::WaveInfo* info;
        if (header_->header.version >= WsdFile::VERSION_WITH_PITCH) {
            if (waveIndex >= waves_->count) {
                return false;
            }
            info = static_cast<const WaveFile::WaveInfo*>(ut::AddOffset(waves_, waves_->offsets[waveIndex]));
        } else {
            const WsdFile::WaveBlockOld* oldWaves = reinterpret_cast<const WsdFile::WaveBlockOld*>(waves_);
            info = static_cast<const WaveFile::WaveInfo*>(ut::AddOffset(oldWaves, oldWaves->offsets[waveIndex]));
        }
        WaveFileReader reader(info);
        return reader.ReadWaveInfo(wave, data);
    }
}

} // namespace detail
} // namespace snd
} // namespace nw4r
