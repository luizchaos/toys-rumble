#include "nw4r/snd_files.h"

namespace nw4r {
namespace snd {
namespace detail {

inline u8 ReadByte(const void* address) {
    return *static_cast<const u8*>(address);
}

bool BankFileReader::IsValidFileHeader(const void* file) {
    const ut::BinaryFileHeader* header = static_cast<const ut::BinaryFileHeader*>(file);
    if (header->signature != BankFile::SIGNATURE) {
        return false;
    }
    if (header->version < BankFile::VERSION_MIN) {
        return false;
    }
    if (header->version > BankFile::VERSION) {
        return false;
    }
    return true;
}

BankFileReader::BankFileReader(const void* file) : header_(NULL), data_(NULL), waves_(NULL) {
    if (!IsValidFileHeader(file)) {
        return;
    }
    header_ = static_cast<const BankFile::Header*>(file);
    if (header_->dataOffset != 0) {
        data_ = static_cast<const BankFile::DataBlock*>(ut::AddOffset(header_, header_->dataOffset));
    }
    if (header_->waveOffset != 0) {
        waves_ = static_cast<const BankFile::WaveBlock*>(ut::AddOffset(header_, header_->waveOffset));
    }
}

const BankFile::InstParam* BankFileReader::GetInstParam(int program, int key, int velocity) const {
    if (header_ == NULL) {
        return NULL;
    }
    if (program < 0 || program >= static_cast<int>(data_->instruments.count)) {
        return NULL;
    }
    const BankFile::DataRegion* region = &data_->instruments.items[program];
    if (region->dataType == BankFile::DATA_TYPE_INVALID) {
        return NULL;
    }
    if (region->dataType != BankFile::DATA_TYPE_INST) {
        region = GetReferenceToSubRegion(region, key);
        if (region == NULL) {
            return NULL;
        }
    }
    if (region->dataType == BankFile::DATA_TYPE_INVALID) {
        return NULL;
    }
    if (region->dataType != BankFile::DATA_TYPE_INST) {
        region = GetReferenceToSubRegion(region, velocity);
        if (region == NULL) {
            return NULL;
        }
    }
    if (region->dataType != BankFile::DATA_TYPE_INST) {
        return NULL;
    }
    return Util::GetDataRefAddress1(*region, &data_->instruments);
}

bool BankFileReader::ReadInstInfo(InstInfo* info, int program, int key, int velocity) const {
    const BankFile::InstParam* param = GetInstParam(program, key, velocity);
    if (param == NULL) {
        return false;
    }
    if (param->waveLocationType == InstInfo::WaveDataLocation::TYPE_INDEX) {
        if (param->waveIndex < 0) {
            return false;
        }
        info->waveLocation.type = InstInfo::WaveDataLocation::TYPE_INDEX;
        info->waveLocation.index = param->waveIndex;
    } else if (param->waveLocationType == InstInfo::WaveDataLocation::TYPE_ADDRESS) {
        if (param->waveInfo == NULL) {
            return false;
        }
        info->waveLocation.type = InstInfo::WaveDataLocation::TYPE_ADDRESS;
        info->waveLocation.address = param->waveInfo;
    } else if (param->waveLocationType == InstInfo::WaveDataLocation::TYPE_CALLBACK) {
        if (param->waveCallback == NULL) {
            return false;
        }
        info->waveLocation.type = InstInfo::WaveDataLocation::TYPE_CALLBACK;
        info->waveLocation.callback = param->waveCallback;
    } else {
        return false;
    }

    info->attack = param->attack;
    info->hold = param->hold;
    info->decay = param->decay;
    info->sustain = param->sustain;
    info->release = param->release;
    info->originalKey = param->originalKey;
    info->pan = param->pan;
    if (header_->header.version >= BankFile::VERSION_WITH_TUNE) {
        info->volume = param->volume;
        info->tune = param->tune;
    } else {
        info->volume = 127;
        info->tune = 1.0f;
    }
    switch (param->noteOffType) {
    case 0:
        info->noteOffType = InstInfo::NOTE_OFF_TYPE_RELEASE;
        break;
    case 1:
        info->noteOffType = InstInfo::NOTE_OFF_TYPE_IGNORE;
        break;
    default:
        return false;
    }
    info->alternateAssign = param->alternateAssign;
    return true;
}

// `value` is a key or a velocity
const BankFile::DataRegion* BankFileReader::GetReferenceToSubRegion(const BankFile::DataRegion* region,
                                                                    int value) const {
    const BankFile::DataRegion* sub = NULL;
    switch (region->dataType) {
    case BankFile::DATA_TYPE_NONE:
        break;
    case BankFile::DATA_TYPE_INST:
        sub = region;
        break;
    case BankFile::DATA_TYPE_RANGE: {
        const BankFile::RangeTable* table = Util::GetDataRefAddress2(*region, &data_->instruments);
        if (table == NULL) {
            return NULL;
        }
        int index = 0;
        while (value > ReadByte(table->keys + index)) {
            if (++index >= table->count) {
                return NULL;
            }
        }
        u32 offset = index * sizeof(BankFile::DataRegion) + ut::RoundUp(table->count + 1, 4);
        sub = static_cast<const BankFile::DataRegion*>(
            ut::AddOffset(reinterpret_cast<const void*>(offset), ut::GetAddress(table)));
        break;
    }
    case BankFile::DATA_TYPE_INDEX: {
        const BankFile::IndexTable* table = Util::GetDataRefAddress3(*region, &data_->instruments);
        if (table == NULL) {
            return NULL;
        }
        if (value < table->min || value > table->max) {
            return NULL;
        }
        sub = reinterpret_cast<const BankFile::DataRegion*>(table->regions +
                                                            (value - table->min) * sizeof(BankFile::DataRegion));
        break;
    }
    }
    return sub;
}

bool BankFileReader::ReadWaveInfo(WaveInfo* wave, const InstInfo::WaveDataLocation& location, const void* data,
                                  const WaveInfo** waveInfo) const {
    if (waveInfo != NULL) {
        *waveInfo = NULL;
    }
    if (header_ == NULL) {
        return false;
    }

    if (location.type == InstInfo::WaveDataLocation::TYPE_INDEX) {
        int index = location.index;
        if (waves_ == NULL) {
            WaveArchiveReader archive(data);
            const WaveFile::FileHeader* file = archive.GetWaveFile(index);
            if (file == NULL) {
                return false;
            }
            WaveFileReader reader(file);
            return reader.ReadWaveInfo(wave);
        }
        if (index >= waves_->waves.count) {
            return false;
        }
        const WaveFile::WaveInfo* info = Util::GetDataRefAddress0(waves_->waves.items[index], &waves_->waves);
        if (info == NULL) {
            return false;
        }
        WaveFileReader reader(info);
        return reader.ReadWaveInfo(wave, data);
    }

    if (location.type == InstInfo::WaveDataLocation::TYPE_ADDRESS) {
        if (location.address == NULL) {
            return false;
        }
        if (waveInfo != NULL) {
            *waveInfo = location.address;
        }
        *wave = *location.address;
        return true;
    }

    if (location.type == InstInfo::WaveDataLocation::TYPE_CALLBACK) {
        if (location.callback == NULL) {
            return false;
        }
        const WaveInfo* info = location.callback->GetWaveInfo();
        if (info == NULL) {
            return false;
        }
        if (waveInfo != NULL) {
            *waveInfo = info;
        }
        *wave = *info;
        return true;
    }
    return false;
}

} // namespace detail
} // namespace snd
} // namespace nw4r
