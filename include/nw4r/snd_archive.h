#ifndef NW4R_SND_ARCHIVE_H
#define NW4R_SND_ARCHIVE_H

#include "nw4r/snd.h"
#include "nw4r/snd_voice.h"
#include "nw4r/ut_binary_file.h"
#include "nw4r/ut_stream.h"

// The file with all the sounds of the game (.brsar)

namespace nw4r {
namespace snd {
namespace detail {

struct SoundArchiveFile {
    enum {
        SIGNATURE = 'RSAR',
        VERSION = 0x0104,
    };

    enum SoundType {
        SOUND_TYPE_INVALID,
        SOUND_TYPE_SEQ,
        SOUND_TYPE_STRM,
        SOUND_TYPE_WAVE,
    };

    struct Header {
        ut::BinaryFileHeader header;
        u32 symbolOffset;
        u32 symbolSize;
        u32 infoOffset;
        u32 infoSize;
        u32 dataOffset;
        u32 dataSize;
    };

    // A tree that looks at one bit of the name in each node
    struct StringTreeNode {
        enum { FLAG_LEAF = 1 << 0 };

        u16 flags;
        u16 bit;
        u32 left;
        u32 right;
        u32 stringId;
        u32 id;
    };

    struct StringTree {
        u32 root;
        Util::Table<StringTreeNode> nodes;
    };

    struct StringTable {
        Util::Table<u32> offsets;
    };

    struct StringOffsets {
        u32 table;
        u32 soundTree;
        u32 playerTree;
        u32 groupTree;
        u32 bankTree;
    };

    struct SymbolBlock {
        ut::BinaryBlockHeader header;
        StringOffsets offsets;
    };

    struct Sound3DParam {
        u32 flags;
        u8 decayCurve;
        u8 decayRatio;
        u8 dopplerFactor;
    };

    struct SeqSoundInfo {
        u32 dataOffset;
        u32 bankId;
        u32 trackMask;
        u8 channelPriority;
        u8 isReleasePriorityFixed;
        u8 padding[2];
        u32 reserved;
    };

    struct StrmSoundInfo {
        u32 startPosition;
        u16 channelCount; // Before the version 1.4: a bit for each channel
        u16 trackMask;
        u32 reserved;
    };

    struct WaveSoundInfo {
        s32 index;
        u32 trackMask;
        u8 channelPriority;
        u8 isReleasePriorityFixed;
        u8 padding[2];
        u32 reserved;
    };

    typedef Util::DataRef<void, SeqSoundInfo, StrmSoundInfo, WaveSoundInfo> SoundInfoRef;

    struct SoundCommonInfo {
        u32 stringId;
        u32 fileId;
        u32 playerId;
        Util::DataRef<Sound3DParam> param3d;
        u8 volume;
        u8 playerPriority;
        u8 soundType;
        u8 remoteFilter;
        SoundInfoRef info;
        u32 userParams[2];
        u8 panMode;
        u8 panCurve;
        u8 actorPlayerId;
        u8 reserved;
    };

    struct SoundArchivePlayerInfo {
        u16 seqSoundCount;
        u16 seqTrackCount;
        u16 strmSoundCount;
        u16 strmTrackCount;
        u16 strmChannelCount;
        u16 waveSoundCount;
        u16 waveTrackCount;
        u16 padding;
        u32 reserved;
    };

    struct BankInfo {
        u32 stringId;
        u32 fileId;
        u32 reserved;
    };

    struct PlayerInfo {
        u32 stringId;
        u8 playableSoundCount;
        u8 padding[3];
        u32 heapSize;
        u32 reserved;
    };

    struct GroupItemInfo {
        u32 fileId;
        u32 offset;
        u32 size;
        u32 waveDataOffset;
        u32 waveDataSize;
        u32 reserved;
    };

    typedef Util::Table<Util::DataRef<SoundCommonInfo> > SoundTable;
    typedef Util::Table<Util::DataRef<BankInfo> > BankTable;
    typedef Util::Table<Util::DataRef<PlayerInfo> > PlayerTable;
    typedef Util::Table<Util::DataRef<GroupItemInfo> > GroupItemTable;
    typedef Util::Table<Util::DataRef<SoundArchive::FilePos> > FilePosTable;

    struct GroupInfo {
        u32 stringId;
        s32 entryNum;
        Util::DataRef<char> externalPath;
        u32 offset;
        u32 size;
        u32 waveDataOffset;
        u32 waveDataSize;
        Util::DataRef<GroupItemTable> items;
    };

    struct FileInfo {
        u32 fileSize;
        u32 waveDataFileSize;
        s32 entryNum;
        Util::DataRef<char> externalPath;
        Util::DataRef<FilePosTable> positions;
    };

    typedef Util::Table<Util::DataRef<GroupInfo> > GroupTable;
    typedef Util::Table<Util::DataRef<FileInfo> > FileTable;

    struct Info {
        Util::DataRef<SoundTable> sounds;
        Util::DataRef<BankTable> banks;
        Util::DataRef<PlayerTable> players;
        Util::DataRef<FileTable> files;
        Util::DataRef<GroupTable> groups;
        Util::DataRef<SoundArchivePlayerInfo> archivePlayer;
    };

    struct InfoBlock {
        ut::BinaryBlockHeader header;
        Info info;
    };
};

class SoundArchiveFileReader {
public:
    SoundArchiveFileReader();

    void Init(const void* file);
    void SetStringChunk(const void* chunk, u32 size);
    void SetInfoChunk(const void* chunk, u32 size);

    u16 GetVersion() const { return header_.header.version; }
    u32 GetLabelStringChunkOffset() const { return header_.symbolOffset; }
    u32 GetLabelStringChunkSize() const { return header_.symbolSize; }
    u32 GetInfoChunkOffset() const { return header_.infoOffset; }
    u32 GetInfoChunkSize() const { return header_.infoSize; }

    SoundArchive::SoundType GetSoundType(u32 id) const;
    bool ReadSoundInfo(u32 id, SoundArchive::SoundInfo* info) const;
    bool ReadSound3DParam(u32 id, SoundArchive::Sound3DParam* param) const;
    bool ReadSeqSoundInfo(u32 id, SoundArchive::SeqSoundInfo* info) const;
    bool ReadStrmSoundInfo(u32 id, SoundArchive::StrmSoundInfo* info) const;
    bool ReadWaveSoundInfo(u32 id, SoundArchive::WaveSoundInfo* info) const;
    bool ReadBankInfo(u32 id, SoundArchive::BankInfo* info) const;
    bool ReadPlayerInfo(u32 id, SoundArchive::PlayerInfo* info) const;
    bool ReadGroupInfo(u32 id, SoundArchive::GroupInfo* info) const;
    bool ReadGroupItemInfo(u32 id, u32 index, SoundArchive::GroupItemInfo* info) const;
    bool ReadSoundArchivePlayerInfo(SoundArchive::SoundArchivePlayerInfo* info) const;
    u32 GetPlayerCount() const;
    u32 GetGroupCount() const;
    u32 GetSoundUserParam(u32 id) const;
    u32 GetFileCount() const;
    bool ReadFileInfo(u32 id, SoundArchive::FileInfo* info) const;
    bool ReadFilePos(u32 id, u32 index, SoundArchive::FilePos* position) const;
    u32 ConvertLabelStringToSoundId(const char* label) const { return ConvertLabelStringToId(soundTree_, label); }

private:
    static bool IsValidFileHeader(const void* file);

    const void* GetPtrConst(const void* base, u32 offset) const {
        if (offset == 0) {
            return NULL;
        }
        return ut::AddOffset(base, offset);
    }
    const char* GetString(u32 id) const;
    u32 ConvertLabelStringToId(const SoundArchiveFile::StringTree* tree, const char* label) const;
    const SoundArchiveFile::SoundCommonInfo* impl_GetSoundInfo(u32 id) const;
    bool impl_GetSoundInfoOffset(u32 id, SoundArchiveFile::SoundInfoRef* ref) const;
    const SoundArchiveFile::SeqSoundInfo* impl_GetSeqSoundInfo(u32 id) const;
    const SoundArchiveFile::StrmSoundInfo* impl_GetStrmSoundInfo(u32 id) const;
    const SoundArchiveFile::WaveSoundInfo* impl_GetWaveSoundInfo(u32 id) const;
    const SoundArchiveFile::BankInfo* impl_GetBankInfo(u32 id) const;
    const SoundArchiveFile::PlayerInfo* impl_GetPlayerInfo(u32 id) const;
    const SoundArchiveFile::GroupInfo* impl_GetGroupInfo(u32 id) const;

    SoundArchiveFile::Header header_;
    const SoundArchiveFile::Info* info_;
    const void* stringBase_;
    const SoundArchiveFile::StringTable* strings_;
    const SoundArchiveFile::StringTree* soundTree_;
    const SoundArchiveFile::StringTree* playerTree_;
    const SoundArchiveFile::StringTree* groupTree_;
    const SoundArchiveFile::StringTree* bankTree_;
};

} // namespace detail

// The whole file in memory
class MemorySoundArchive : public SoundArchive {
public:
    MemorySoundArchive();
    virtual ~MemorySoundArchive();

    virtual const void* detail_GetFileAddress(u32 id) const;
    virtual const void* detail_GetWaveDataFileAddress(u32 id) const;
    virtual int detail_GetRequiredStreamBufferSize() const;
    virtual ut::FileStream* OpenStream(void* buffer, int size, u32 offset, u32 length) const;
    virtual ut::FileStream* OpenExtStream(void* buffer, int size, const char* path, u32 offset, u32 length) const;

    bool Setup(const void* file);
    void Shutdown();

private:
    class MemoryFileStream;

    const void* file_;
    detail::SoundArchiveFileReader fileReader_;
};

// A part of the file, like a file of its own
class MemorySoundArchive::MemoryFileStream : public ut::FileStream {
public:
    MemoryFileStream(const void* data, u32 size) : data_(data), size_(size), position_(0) {}
    virtual ~MemoryFileStream() {}

    virtual void Close();
    virtual s32 Read(void* buffer, u32 size);
    virtual void Seek(s32 offset, u32 origin);
    virtual bool CanSeek() const { return true; }
    virtual bool CanCancel() const { return true; }
    virtual bool CanAsync() const { return false; }
    virtual bool CanRead() const { return true; }
    virtual bool CanWrite() const { return false; }
    virtual u32 Tell() const { return position_; }
    virtual u32 GetSize() const { return size_; }

private:
    const void* data_;
    u32 size_;
    u32 position_;
};

} // namespace snd
} // namespace nw4r

#endif
