#include "nw4r/snd_stream.h"

namespace nw4r {
namespace snd {
namespace detail {

bool StrmFileReader::IsValidFileHeader(const void* file) {
    const ut::BinaryFileHeader* header = static_cast<const ut::BinaryFileHeader*>(file);
    if (header->signature != StrmFile::SIGNATURE) {
        return false;
    }
    if (header->version < 0x0100) {
        return false;
    }
    if (header->version > StrmFile::VERSION) {
        return false;
    }
    return true;
}

StrmFileReader::StrmFileReader() : header_(NULL), head_(NULL) {}

void StrmFileReader::Setup(const void* file) {
    if (!IsValidFileHeader(file)) {
        return;
    }
    header_ = static_cast<const StrmFile::Header*>(file);
    head_ = static_cast<const StrmFile::HeadBlock*>(ut::AddOffset(header_, header_->headOffset));
    const StrmFile::DataInfo* info = Util::GetDataRefAddress0(head_->info, &head_->info);
}

int StrmFileReader::GetTrackCount() const {
    const StrmFile::TrackTable* table = Util::GetDataRefAddress0(head_->tracks, &head_->info);
    return table->count;
}

int StrmFileReader::GetChannelCount() const {
    const StrmFile::ChannelTable* table = Util::GetDataRefAddress0(head_->channels, &head_->info);
    return table->count;
}

bool StrmFileReader::ReadStrmInfo(StrmInfo* info) const {
    const StrmFile::DataInfo* source = Util::GetDataRefAddress0(head_->info, &head_->info);
    info->format = GetSampleFormatFromStrmFileFormat(source->format);
    info->isLoop = source->isLoop;
    info->channelCount = source->channelCount;
    info->sampleRate = (source->sampleRateHigh << 16) + source->sampleRate;
    info->blockHeaderOffset = source->blockHeaderOffset;
    info->loopStart = source->loopStart;
    info->loopEnd = source->loopEnd;
    info->dataOffset = source->dataOffset;
    info->blockCount = source->blockCount;
    info->blockSize = source->blockSize;
    info->blockSamples = source->blockSamples;
    info->lastBlockSize = source->lastBlockSize;
    info->lastBlockSamples = source->lastBlockSamples;
    info->lastBlockPaddedSize = source->lastBlockPaddedSize;
    info->adpcmInterval = source->adpcmInterval;
    info->adpcmSize = source->adpcmSize;
    return true;
}

bool StrmFileReader::ReadStrmTrackInfo(StrmTrackInfo* info, int track) const {
    const StrmFile::TrackTable* table = Util::GetDataRefAddress0(head_->tracks, &head_->info);
    if (track >= table->count) {
        return false;
    }
    switch (table->type) {
    case 0: {
        const StrmFile::TrackInfo* source = Util::GetDataRefAddress0(table->tracks[track], &head_->info);
        if (source == NULL) {
            return false;
        }
        info->volume = 127;
        info->pan = 64;
        info->channelCount = source->channelCount;
        int count = ut::Min(info->channelCount, static_cast<int>(StrmFile::TRACK_CHANNEL_MAX));
        for (int i = 0; i < count; i++) {
            info->channels[i] = source->channels[i];
        }
        break;
    }
    case 1: {
        const StrmFile::TrackInfoEx* source = Util::GetDataRefAddress1(table->tracks[track], &head_->info);
        if (source == NULL) {
            return false;
        }
        info->volume = source->volume;
        info->pan = source->pan;
        info->channelCount = source->channelCount;
        int count = ut::Min(info->channelCount, static_cast<int>(StrmFile::TRACK_CHANNEL_MAX));
        for (int i = 0; i < count; i++) {
            info->channels[i] = source->channels[i];
        }
        break;
    }
    default:
        break;
    }
    return true;
}

bool StrmFileReader::ReadAdpcmInfo(AdpcmParam* param, AdpcmLoopParam* loopParam, int channel) const {
    const StrmFile::DataInfo* info = Util::GetDataRefAddress0(head_->info, &head_->info);
    if (info->format != StrmFile::FORMAT_ADPCM) {
        return false;
    }
    const StrmFile::ChannelTable* table = Util::GetDataRefAddress0(head_->channels, &head_->info);
    if (channel >= table->count) {
        return false;
    }
    const StrmFile::ChannelInfo* channelInfo = Util::GetDataRefAddress0(table->channels[channel], &head_->info);
    const StrmFile::AdpcmInfo* source = Util::GetDataRefAddress0(channelInfo->adpcm, &head_->info);
    *param = source->param;
    *loopParam = source->loopParam;
    return true;
}

SampleFormat StrmFileReader::GetSampleFormatFromStrmFileFormat(u8 format) {
    switch (format) {
    case StrmFile::FORMAT_ADPCM:
        return SAMPLE_FORMAT_DSP_ADPCM;
    case StrmFile::FORMAT_PCM16:
        return SAMPLE_FORMAT_PCM_S16;
    case StrmFile::FORMAT_PCM8:
        return SAMPLE_FORMAT_PCM_S8;
    default:
        return SAMPLE_FORMAT_DSP_ADPCM;
    }
}

bool StrmFileLoader::LoadFileHeader(void* buffer, u32 size) {
    u8 headerBuffer[32 + HEADER_ALIGNED_SIZE];
    stream_.Seek(0, ut::FileStream::SEEK_ORIGIN_BEG);
    s32 readSize = stream_.Read(ut::RoundUp(headerBuffer, 32), HEADER_ALIGNED_SIZE);
    if (readSize != HEADER_ALIGNED_SIZE) {
        return false;
    }
    StrmFile::Header* header = static_cast<StrmFile::Header*>(ut::RoundUp(headerBuffer, 32));
    StrmFileReader reader;
    if (!reader.IsValidFileHeader(header)) {
        return false;
    }
    if (header->adpcmOffset > size) {
        return false;
    }

    u32 loadSize = header->headOffset + header->headSize;
    stream_.Seek(0, ut::FileStream::SEEK_ORIGIN_BEG);
    readSize = stream_.Read(buffer, loadSize);
    if (readSize != loadSize) {
        return false;
    }
    reader_.Setup(buffer);
    return true;
}

int StrmFileLoader::GetTrackCount() const {
    if (!reader_.IsAvailable()) {
        return 0;
    }
    return reader_.GetTrackCount();
}

int StrmFileLoader::GetChannelCount() const {
    if (!reader_.IsAvailable()) {
        return 0;
    }
    return reader_.GetChannelCount();
}

bool StrmFileLoader::ReadStrmInfo(StrmFileReader::StrmInfo* info) const {
    if (!reader_.IsAvailable()) {
        return false;
    }
    reader_.ReadStrmInfo(info);
    return true;
}

bool StrmFileLoader::ReadStrmTrackInfo(StrmFileReader::StrmTrackInfo* info, int track) const {
    if (!reader_.IsAvailable()) {
        return false;
    }
    reader_.ReadStrmTrackInfo(info, track);
    return true;
}

bool StrmFileLoader::ReadAdpcmInfo(AdpcmParam* param, AdpcmLoopParam* loopParam, int channel) const {
    if (!reader_.IsAvailable()) {
        return false;
    }
    reader_.ReadAdpcmInfo(param, loopParam, channel);
    return true;
}

// The state of the decoder at the start of a block
bool StrmFileLoader::ReadAdpcBlockData(u16* yn1, u16* yn2, int block, int channelCount) {
    if (!reader_.IsAvailable()) {
        return false;
    }
    s32 offset = reader_.GetAdpcBlockOffset() + block * channelCount * (sizeof(u16) * 2) +
                 sizeof(ut::BinaryBlockHeader);
    stream_.Seek(offset, ut::FileStream::SEEK_ORIGIN_BEG);
    u32 size = channelCount * (sizeof(u16) * 2);
    u16 buffer[2 * 8] __attribute__((aligned(32)));
    int readSize = stream_.Read(buffer, sizeof(buffer));
    if (readSize != sizeof(buffer)) {
        return false;
    }
    for (int i = 0; i < channelCount; i++) {
        yn1[i] = buffer[i * 2];
        yn2[i] = buffer[i * 2 + 1];
    }
    return true;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
