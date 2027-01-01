#include "nw4r/snd_files.h"

namespace nw4r {
namespace snd {
namespace detail {

WaveFileReader::WaveFileReader(const WaveFile::FileHeader* file) : info_(NULL) {
    const WaveFile::InfoBlock* block =
        static_cast<const WaveFile::InfoBlock*>(ut::AddOffset(file, file->infoOffset));
    if (block == NULL) {
        return;
    }
    info_ = &block->wave;
}

WaveFileReader::WaveFileReader(const WaveFile::WaveInfo* info) : info_(info) {}

SampleFormat WaveFileReader::GetSampleFormatFromWaveFileFormat(u8 format) {
    switch (format) {
    case WaveFile::FORMAT_ADPCM:
        return SAMPLE_FORMAT_DSP_ADPCM;
    case WaveFile::FORMAT_PCM16:
        return SAMPLE_FORMAT_PCM_S16;
    case WaveFile::FORMAT_PCM8:
        return SAMPLE_FORMAT_PCM_S8;
    default:
        return SAMPLE_FORMAT_DSP_ADPCM;
    }
}

bool WaveFileReader::ReadWaveInfo(WaveInfo* wave, const void* data) const {
    SampleFormat format = GetSampleFormatFromWaveFileFormat(info_->format);
    wave->format = format;
    wave->channelCount = info_->channelCount;
    wave->sampleRate = (info_->sampleRateHi << 16) + info_->sampleRateLo;
    wave->isLoop = info_->isLoop;
    wave->loopStart = AxVoice::GetSampleByDspAddress(NULL, info_->loopStart, format);
    wave->loopEnd = AxVoice::GetSampleByDspAddress(NULL, info_->loopEnd, format) + 1;

    const u32* channelOffsets = static_cast<const u32*>(ut::AddOffset(info_, info_->channelTableOffset));
    for (int i = 0; i < info_->channelCount; i++) {
        if (i >= CHANNEL_MAX) {
            continue;
        }
        ChannelParam& channel = wave->channels[i];
        const WaveFile::WaveChannelInfo* channelInfo =
            static_cast<const WaveFile::WaveChannelInfo*>(ut::AddOffset(info_, channelOffsets[i]));
        if (channelInfo->adpcmOffset != 0) {
            const WaveFile::AdpcmInfo* adpcm =
                static_cast<const WaveFile::AdpcmInfo*>(ut::AddOffset(info_, channelInfo->adpcmOffset));
            channel.adpcmParam = adpcm->param;
            channel.adpcmLoopParam = adpcm->loopParam;
        }
        channel.data = const_cast<void*>(GetWaveDataAddress(channelInfo, data));
    }
    return true;
}

// Without `data`, the sound is in the same file
const void* WaveFileReader::GetWaveDataAddress(const WaveFile::WaveChannelInfo* channel, const void* data) const {
    const void* address = NULL;
    bool isInFile = data == NULL;
    if (data == NULL) {
        data = info_;
    }
    switch (info_->dataLocationType) {
    case WaveFile::DATA_LOCATION_OFFSET:
        address = ut::AddOffset(data, info_->dataLocation);
        if (isInFile) {
            address = ut::AddOffset(address, sizeof(ut::BinaryBlockHeader));
        }
        break;
    case WaveFile::DATA_LOCATION_ADDRESS:
        address = reinterpret_cast<const void*>(info_->dataLocation);
        break;
    default:
        return NULL;
    }
    address = ut::AddOffset(address, channel->dataOffset);
    return address;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
