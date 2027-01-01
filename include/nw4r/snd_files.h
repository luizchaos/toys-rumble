#ifndef NW4R_SND_FILES_H
#define NW4R_SND_FILES_H

#include "nw4r/snd_voice.h"
#include "nw4r/ut_binary_file.h"

// The files of sounds (.brwar, .brbnk, .brseq and .brwsd) and what reads them

namespace nw4r {
namespace snd {
namespace detail {

// A sound (.brwav)
struct WaveFile {
    enum Format {
        FORMAT_PCM8,
        FORMAT_PCM16,
        FORMAT_ADPCM,
    };

    enum DataLocation {
        DATA_LOCATION_OFFSET,
        DATA_LOCATION_ADDRESS,
    };

    struct FileHeader {
        ut::BinaryFileHeader header;
        u32 infoOffset;
        u32 infoSize;
        u32 dataOffset;
        u32 dataSize;
    };

    // The offsets start here. The positions are in the units of the DSP.
    struct WaveInfo {
        u8 format;
        u8 isLoop;
        u8 channelCount;
        u8 sampleRateHi;
        u16 sampleRateLo;
        u8 dataLocationType;
        u8 padding;
        u32 loopStart;
        u32 loopEnd;
        u32 channelTableOffset;
        u32 dataLocation;
        u32 reserved;
    };

    struct WaveChannelInfo {
        u32 dataOffset;
        u32 adpcmOffset;
        u32 volumeFrontLeft;
        u32 volumeFrontRight;
        u32 volumeRearLeft;
        u32 volumeRearRight;
        u32 reserved;
    };

    struct AdpcmInfo {
        AdpcmParam param;
        AdpcmLoopParam loopParam;
        u16 padding;
    };

    struct InfoBlock {
        ut::BinaryBlockHeader header;
        WaveInfo wave;
    };
};

class WaveFileReader {
public:
    explicit WaveFileReader(const WaveFile::FileHeader* file);
    explicit WaveFileReader(const WaveFile::WaveInfo* info);

    bool ReadWaveInfo(WaveInfo* wave) const { return ReadWaveInfo(wave, NULL); }
    bool ReadWaveInfo(WaveInfo* wave, const void* data) const;
    const void* GetWaveDataAddress(const WaveFile::WaveChannelInfo* channel, const void* data) const;

    static SampleFormat GetSampleFormatFromWaveFileFormat(u8 format);

private:
    const WaveFile::WaveInfo* info_;
};

// Many sounds (.brwar)
struct WaveArchive {
    enum {
        SIGNATURE = 'RWAR',
        VERSION = 0x0100,
    };

    struct FileHeader {
        ut::BinaryFileHeader header;
        u32 tableOffset;
        u32 tableSize;
        u32 dataOffset;
        u32 dataSize;
    };

    struct TableItem {
        Util::DataRef<WaveFile::FileHeader> file;
        u32 size;
    };

    struct TableBlock {
        ut::BinaryBlockHeader header;
        Util::Table<TableItem> files;
    };

    struct DataBlock {
        ut::BinaryBlockHeader header;
        u8 data[1];
    };
};

class WaveArchiveReader {
public:
    explicit WaveArchiveReader(const void* file);

    const WaveFile::FileHeader* GetWaveFile(int index) const;

private:
    bool VerifyFileHeader(const void* file);

    const WaveArchive::TableBlock* table_;
    const WaveArchive::DataBlock* data_;
};

// The instruments of the music (.brbnk)
struct BankFile {
    enum {
        SIGNATURE = 'RBNK',
        VERSION_MIN = 0x0100,
        VERSION_WITH_TUNE = 0x0101,
        VERSION = 0x0102,
    };

    enum DataType {
        DATA_TYPE_NONE,
        DATA_TYPE_INST,
        DATA_TYPE_RANGE,
        DATA_TYPE_INDEX,
        DATA_TYPE_INVALID,
    };

    struct InstParam {
        union {
            s32 waveIndex;
            const WaveInfo* waveInfo;
            WaveDataLocationCallback* waveCallback;
        };
        u8 attack;
        u8 decay;
        u8 sustain;
        u8 release;
        u8 hold;
        u8 waveLocationType;
        u8 noteOffType;
        u8 alternateAssign;
        u8 originalKey;
        u8 volume;
        u8 pan;
        u8 padding;
        float tune;
        Util::DataRef<void> lfoTable;
        Util::DataRef<void> envelopeTable;
        Util::DataRef<void> randomizerTable;
        u32 reserved;
    };

    // An instrument for each range of keys or velocities. The regions come after the keys.
    struct RangeTable {
        u8 count;
        u8 keys[1];
    };

    // An instrument for each key or velocity
    struct IndexTable {
        u8 min;
        u8 max;
        u16 reserved;
        u8 regions[1];
    };

    typedef Util::DataRef<void, InstParam, RangeTable, IndexTable> DataRegion;
    typedef Util::DataRef<WaveFile::WaveInfo> WaveRegion;

    struct Header {
        ut::BinaryFileHeader header;
        u32 dataOffset;
        u32 dataSize;
        u32 waveOffset;
        u32 waveSize;
    };

    struct DataBlock {
        ut::BinaryBlockHeader header;
        Util::Table<DataRegion> instruments;
    };

    struct WaveBlock {
        ut::BinaryBlockHeader header;
        Util::Table<WaveRegion> waves;
    };
};

// An instrument
struct InstInfo {
    enum NoteOffType {
        NOTE_OFF_TYPE_RELEASE,
        NOTE_OFF_TYPE_IGNORE,
    };

    struct WaveDataLocation {
        enum Type {
            TYPE_INDEX,
            TYPE_ADDRESS,
            TYPE_CALLBACK,
        };

        Type type;
        union {
            s32 index;
            const WaveInfo* address;
            WaveDataLocationCallback* callback;
        };
    };

    WaveDataLocation waveLocation;
    u8 attack;
    u8 hold;
    u8 decay;
    u8 sustain;
    u8 release;
    NoteOffType noteOffType;
    u8 alternateAssign;
    u8 originalKey;
    u8 pan;
    u8 volume;
    float tune;
};

class BankFileReader {
public:
    explicit BankFileReader(const void* file);

    bool ReadInstInfo(InstInfo* info, int program, int key, int velocity) const;
    // `waveInfo` receives the WaveInfo that is already in memory, if there is one
    bool ReadWaveInfo(WaveInfo* wave, const InstInfo::WaveDataLocation& location, const void* data,
                      const WaveInfo** waveInfo) const;

private:
    static bool IsValidFileHeader(const void* file);
    const BankFile::InstParam* GetInstParam(int program, int key, int velocity) const;
    const BankFile::DataRegion* GetReferenceToSubRegion(const BankFile::DataRegion* region, int value) const;

    const BankFile::Header* header_;
    const BankFile::DataBlock* data_;
    const BankFile::WaveBlock* waves_;
};

// What a track of the music wants to play
struct NoteOnInfo {
    int program;
    int key;
    int velocity;
    int length;
    int pan;
    int priority;
    int outCount;
    Channel::ChannelCallback callback;
    u32 callbackArg;
};

class Bank {
public:
    explicit Bank(const void* file);
    ~Bank();

    Channel* NoteOn(const NoteOnInfo& info) const;
    void SetWaveDataAddress(const void* data) { waveData_ = data; }

private:
    BankFileReader reader_;
    const void* waveData_;
};

// A music (.brseq)
struct SeqFile {
    enum {
        SIGNATURE = 'RSEQ',
        VERSION = 0x0100,
    };

    struct Header {
        ut::BinaryFileHeader header;
        u32 dataOffset;
        u32 dataSize;
        u32 labelOffset;
        u32 labelSize;
    };

    struct LabelInfo {
        u32 offset;
        u32 nameLength;
        char name[1];
    };

    struct LabelBlock {
        ut::BinaryBlockHeader header;
        Util::Table<u32> labels;
    };

    struct DataBlock {
        ut::BinaryBlockHeader header;
        u32 baseOffset;
    };
};

class SeqFileReader {
public:
    explicit SeqFileReader(const void* file);

    const void* GetBaseAddress() const;
    bool ReadOffsetByLabel(const char* label, u32* offset) const;

private:
    static bool IsValidFileHeader(const void* file);

    const SeqFile::Header* header_;
    const SeqFile::DataBlock* data_;
};

struct WaveSoundInfo {
    float pitch;
    u8 pan;
    u8 surroundPan;
    u8 fxSendA;
    u8 fxSendB;
    u8 fxSendC;
    u8 mainSend;
};

struct WaveSoundNoteInfo {
    s32 waveIndex;
    u8 attack;
    u8 hold;
    u8 decay;
    u8 sustain;
    u8 release;
    u8 originalKey;
    u8 pan;
    u8 surroundPan;
    u8 volume;
    float pitch;
};

// Sound effects (.brwsd)
struct WsdFile {
    enum {
        SIGNATURE = 'RWSD',
        VERSION_MIN = 0x0100,
        VERSION_WITH_PITCH = 0x0101,
        VERSION_WITH_SENDS = 0x0102,
        VERSION = 0x0103,
    };

    struct Header {
        ut::BinaryFileHeader header;
        u32 dataOffset;
        u32 dataSize;
        u32 waveOffset;
        u32 waveSize;
    };

    struct WsdInfo {
        float pitch;
        u8 pan;
        u8 surroundPan;
        u8 fxSendA;
        u8 fxSendB;
        u8 fxSendC;
        u8 mainSend;
        u8 padding[2];
        Util::DataRef<void> envelopeTable;
        Util::DataRef<void> randomizerTable;
        u32 reserved;
    };

    struct TrackInfo;
    typedef Util::Table<Util::DataRef<TrackInfo> > TrackInfoTable;

    struct NoteInfo {
        s32 waveIndex;
        u8 attack;
        u8 decay;
        u8 sustain;
        u8 release;
        u8 hold;
        u8 padding[3];
        u8 originalKey;
        u8 volume;
        u8 pan;
        u8 surroundPan;
        float pitch;
        Util::DataRef<void> lfoTable;
        Util::DataRef<void> envelopeTable;
        Util::DataRef<void> randomizerTable;
        u32 reserved;
    };

    typedef Util::Table<Util::DataRef<NoteInfo> > NoteInfoTable;

    struct Wsd {
        Util::DataRef<WsdInfo> info;
        Util::DataRef<TrackInfoTable> tracks;
        Util::DataRef<NoteInfoTable> notes;
    };

    struct DataBlock {
        ut::BinaryBlockHeader header;
        u32 count;
        Util::DataRef<Wsd> sounds[1];
    };

    struct WaveBlock {
        ut::BinaryBlockHeader header;
        u32 count;
        u32 offsets[1];
    };

    // Of the version 1.0
    struct WaveBlockOld {
        ut::BinaryBlockHeader header;
        u32 offsets[1];
    };
};

class WsdFileReader {
public:
    explicit WsdFileReader(const void* file);

    bool ReadWaveInfo(int waveIndex, WaveInfo* wave, const void* data) const;
    bool ReadWaveSoundInfo(WaveSoundInfo* info, int index) const;
    bool ReadWaveSoundNoteInfo(WaveSoundNoteInfo* note, int index, int noteIndex) const;

private:
    bool IsValidFileHeader(const void* file);

    const WsdFile::Header* header_;
    const WsdFile::DataBlock* data_;
    const WsdFile::WaveBlock* waves_;
};

} // namespace detail
} // namespace snd
} // namespace nw4r

#endif
