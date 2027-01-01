#ifndef REVOLUTION_FA_INTERNAL_H
#define REVOLUTION_FA_INTERNAL_H

#include "revolution/fa.h"
#include "revolution/os/OSMessage.h"
#include "revolution/os/OSSemaphore.h"
#include "revolution/os/OSThread.h"

// The inside of the FAT file system. From the lowest level to the highest one:
// disks, with a driver for each device; partitions of the disks; volumes, one for each partition, with a cache of
// sectors; the allocation table; the entries of the directories; files and directories.

#ifdef __cplusplus
extern "C" {
#endif

// Functions of the C library

s32 FaToUpper(s32 c);
void* FaCopy(void* dst, const void* src, u32 size);
void* FaFill(void* dst, s32 value, u32 size);
s32 FaCompare(const void* a, const void* b, u32 size);
u32 FaStrLen(const s8* text);
s8* FaStrCopy(s8* dst, const s8* src);
s32 FaStrCompare(const s8* a, const s8* b);
s32 FaStrCompareN(const s8* a, const s8* b, u32 length);
u32 FaWideLen(const u16* text);
u16* FaWideCopy(u16* dst, const u16* src);
s32 FaWideCompare(const u16* a, const u16* b);
s32 FaWideCompareN(const u16* a, const u16* b, u32 length);

u16 FaReadLittle16(const u8* data);
void FaSwapWide(u8* text, u32 size);

// Text

// How many bytes a character has in each encoding, in one number
s32 FaPackWidths(s16 narrow, s16 wide);
void FaUnpackWidths(s32 widths, s16* narrow, s16* wide);

// For each character from the space: 1 if a long name can have it, and 2 if a short name can
extern const u8 kFaNameChars[96];

struct PF_CHARCODE {
    s32 (*toUnicode)(const s8* text, u16* unicode); // These give how many bytes they read and wrote
    s32 (*fromUnicode)(const u16* unicode, s8* text);
    s32 (*getWidth)(const s8* text);
    u32 (*isWide)(s8 c, u32 position);
    s32 (*getUnicodeWidth)(const u16* unicode);
    u32 (*isUnicodeWide)(u16 c, u32 position);
};

typedef enum FaEncoding {
    FA_ENCODING_NARROW = 1, // Of the volume set: Shift-JIS
    FA_ENCODING_UNICODE = 2,
    FA_ENCODING_MASK = 3,
} FaEncoding;

typedef enum FaPosition {
    FA_POSITION_START = 1,
    FA_POSITION_END = 2,
    FA_POSITION_MARK = 3,
} FaPosition;

typedef struct FaString {
    const s8* start;
    const s8* end;
    const s8* mark;
    u32 encoding;
} FaString;

void FaStringSetEncoding(FaString* string, u32 encoding);
u32 FaStringGetEncoding(FaString* string);
void FaStringSetMark(FaString* string, const s8* mark);
const s8* FaStringGetPosition(FaString* string, u32 position);
void FaStringSkip(FaString* string, s16 count);
s32 FaStringInit(FaString* string, const s8* text, u32 encoding);
u16 FaStringGetSize(FaString* string);
u16 FaStringGetLength(FaString* string, u32 position);
s32 FaStringCompare(const FaString* string, const s8* text);
s32 FaStringCompareAt(FaString* string, const s8* text, u32 position, s32 offset, u16 length);
void FaStringToUpper(FaString* string, u16 length, s8* dst);

// Disks and partitions

typedef enum FaDiskError {
    FA_DISK_OK = 0,
    FA_DISK_NOT_BOOT_SECTOR = 2,
    FA_DISK_NO_LAYOUT = 3,
    FA_DISK_BAD_LAYOUT = 4,
    FA_DISK_NO_PARTITION = 7,
    FA_DISK_TOO_MANY_DISKS = 8,
    FA_DISK_TOO_MANY_PARTITIONS = 10,
    FA_DISK_ALREADY_INITIALIZED = 11,
    FA_DISK_ALREADY_MOUNTED = 12,
    FA_DISK_NOT_INITIALIZED = 13,
    FA_DISK_NOT_MOUNTED = 14,
    FA_DISK_NO_ACCESS = 15,
    FA_DISK_IN_USE = 16,
    FA_DISK_IN_MOUNT = 17,
    FA_DISK_OUT_OF_RANGE = 18,
    FA_DISK_DRIVER = 21, // The partition has the error of the driver
} FaDiskError;

#define FA_MAX_DISKS 26

#define FA_SWAP16(x) ((u16)((((x) >> 8) & 0xFF) | (((x) & 0xFF) << 8)))
#define FA_SWAP32(x) ((((x) << 24) | (((x) << 8) & 0xFF0000)) | (((x) >> 24) | (((x) >> 8) & 0xFF00)))
#define FA_LOAD16(data, offset)                                                                                        \
    (((u32)((data) + (offset)) & 1) ? (u16)((data)[offset] | ((data)[(offset) + 1] << 8))                              \
                                    : FA_SWAP16(*(u16*)((data) + (((offset) + 1) & ~1))))
#define FA_LOAD32(data) FA_SWAP32(*(u32*)(data))

typedef enum FatType {
    FAT12,
    FAT16,
    FAT32,
} FatType;

// What the first sector of a partition says, and what results from it
typedef struct FatLayout {
    u16 sectorSize;
    u16 reservedSectors;
    u16 rootEntries; // Not in FAT32, whose root is a directory like the others
    u8 clusterSectors;
    u8 tables;
    u32 sectors;
    u32 tableSectors;
    u32 rootCluster;
    u16 infoSector;
    u16 backupSector;
    u16 tableFlags;
    u8 media;
    FatType type;
    u8 sectorShift;
    u8 clusterShift;
    u8 activeTables;
    u16 rootSectors;
    u32 firstTableSector;
    u32 firstRootSector;
    u32 firstDataSector;
    u32 clusters;
} FatLayout;

#define FA_MEDIA_PROTECTED 1
#define FA_MEDIA_FORMAT_PARAM 2
#define FA_MEDIA_FLAG_8 8

typedef struct FaDiskInfo {
    u32 sectors;
    u16 cylinders;
    u8 heads;
    u8 trackSectors;
    u16 sectorSize;
    u32 flags;
    void* formatParam;
} FaDiskInfo;

typedef struct FaDisk FaDisk;
typedef struct FaPartition FaPartition;

typedef struct FaDriver {
    s32 (*init)(FaDisk* disk);
    s32 (*finalize)(FaDisk* disk);
    s32 (*mount)(FaDisk* disk);
    s32 (*unmount)(FaDisk* disk);
    s32 (*format)(FaDisk* disk, const u8* param);
    s32 (*read)(FaDisk* disk, u8* data, u32 block, u32 count, u32* done);
    s32 (*write)(FaDisk* disk, const u8* data, u32 block, u32 count, u32* done);
    s32 (*getInfo)(FaDisk* disk, FaDiskInfo* info);
} FaDriver;

typedef struct FaDiskDriver {
    FaDriver* funcs;
    u32 param;
} FaDiskDriver;

typedef struct FaDiskSetup {
    s32 (*getDriver)(FaDiskDriver* driver, u32 param);
    u32 param;
} FaDiskSetup;

#define FA_DISK_USED 1
#define FA_DISK_PROTECTED 2
#define FA_DISK_INSERTED 4

struct FaDisk {
    u32 flags;
    FaDiskDriver driver;
    s16 initCount; // How many partitions did it
    s16 mountCount;
    u32 _10[2];
    FaDiskInfo info;
    FaPartition* partition; // The last one that used the disk
};

typedef void (*FaMediaCallback)(FaPartition* partition);

typedef struct FaMediaCallbacks {
    FaMediaCallback insert;
    FaMediaCallback eject;
} FaMediaCallbacks;

#define FA_PARTITION_USED 1
#define FA_PARTITION_MEDIA_CHANGED 2
#define FA_PARTITION_INITIALIZED 4
#define FA_PARTITION_MOUNTED 8

struct FaPartition {
    u32 flags;
    FaDisk* disk;
    u32 index;
    u32 start;
    u32 sectors;
    s32 driverError;
    u32 _18[2];
    FaMediaCallbacks callbacks;
};

typedef struct FaDiskSet {
    u16 partitionCount;
    u16 diskCount;
    FaDisk disks[FA_MAX_DISKS];
    FaPartition partitions[FA_MAX_DISKS];
} FaDiskSet;

extern FaDiskSet gFaDiskSet;

s32 FaManagerInit(u32 config, void* param);
s32 FaManagerOpenDisk(FaDiskSetup* setup, FaDisk** disk);
s32 FaManagerCloseDisk(FaDisk* disk);
s32 FaManagerOpenPartition(FaDisk* disk, s32 index, FaPartition** partition);
s32 FaManagerClosePartition(FaPartition* partition);

void FatLayoutCalculate(FatLayout* layout);
s32 FatLayoutRead(FatLayout* layout, u8* sector);
s32 FatLayoutReadInfo(FatLayout* layout, u8* sector, u32* freeClusters, u32* nextCluster);
BOOL FatIsBootSector(u8* sector);

// If the sector has the table of the partitions
s32 FatCheckPartitionTable(u8* sector, u32 sectors, u32* isTable);

s32 FaDiskInitSet(void);
s32 FaDiskOpen(FaDiskSetup* setup, FaDisk** disk);
s32 FaDiskClose(FaDisk* disk);
s32 FaDiskSetPartition(FaDisk* disk, FaPartition* partition);
s32 FaDiskGetInfo(FaDisk* disk, FaDiskInfo* info);
s32 FaDiskGetSectorSize(FaDisk* disk, u16* size);
s32 FaDiskInit(FaDisk* disk);
s32 FaDiskMount(FaDisk* disk);
s32 FaDiskFormat(FaDisk* disk, const u8* param);
s32 FaDiskRead(FaDisk* disk, u8* data, u32 sector, u32 count, u16 sectorSize, u32* done);
s32 FaDiskWrite(FaDisk* disk, const u8* data, u32 sector, u32 count, u16 sectorSize, u32* done);
s32 FaDiskUnmount(FaDisk* disk, u32 isForced);
s32 FaDiskFinalize(FaDisk* disk);
void FaDiskOnEject(FaDisk* disk);
void FaDiskOnInsert(FaDisk* disk);

s32 FaPartitionFind(FaPartition* partition);
u32 FaPartitionToDisk(FaPartition* partition, u32 sector, u16 sectorSize);
s32 FaPartitionOpen(FaDisk* disk, u32 index, FaPartition** partition);
s32 FaPartitionClose(FaPartition* partition);
u32 FaPartitionIsInitialized(FaPartition* partition);
void FaPartitionSetDriverError(FaPartition* partition, s32 error);
s32 FaPartitionGetDriverError(FaPartition* partition);
s32 FaPartitionGetInfo(FaPartition* partition, FaDiskInfo* info);
s32 FaPartitionInit(FaPartition* partition);
s32 FaPartitionMount(FaPartition* partition);
s32 FaPartitionFormat(FaPartition* partition, const u8* param);
s32 FaPartitionRead(FaPartition* partition, u8* data, u32 sector, u32 count, u16 sectorSize, u32* done);
s32 FaPartitionWrite(FaPartition* partition, const u8* data, u32 sector, u32 count, u16 sectorSize, u32* done);
s32 FaPartitionUnmount(FaPartition* partition, u32 isForced);
s32 FaPartitionFinalize(FaPartition* partition);
s32 FaPartitionSetCallbacks(FaPartition* partition, FaMediaCallbacks* callbacks);
s32 FaPartitionClearCallbacks(FaPartition* partition);
void FaPartitionOnMediaChange(FaDisk* disk, u32 isInserted);

// Volumes

typedef struct FaVolume FaVolume;

// Until where a file was read, to not follow the chain of its clusters from the start
typedef struct FaHint {
    u32 index;
    u32 cluster;
    u32 stamp;
} FaHint;

typedef struct FaChainPosition {
    u32 index;
    u32 cluster;
} FaChainPosition;

typedef struct FaLastCluster {
    u32 cluster;
    u32 maxIndex;
} FaLastCluster;

// A table of the user with one of each `interval` clusters of a file, to seek faster
typedef struct FaClusterTable {
    u32* clusters;
    u16 interval;
    u16 offset;
    u32 position;
    u32 maxCount;
    u32 savedIndex;
} FaClusterTable;

// The chain of the clusters of a file or directory
typedef struct FaChain {
    u32 stamp;
    u32 start;
    u32* startAddress;
    FaLastCluster last;
    FaChainPosition lastAccess;
    FaClusterTable table;
    FaHint* hint;
    FaVolume* volume;
} FaChain;

#define FA_ATTRIBUTE_READ_ONLY 0x01
#define FA_ATTRIBUTE_HIDDEN 0x02
#define FA_ATTRIBUTE_SYSTEM 0x04
#define FA_ATTRIBUTE_VOLUME 0x08
#define FA_ATTRIBUTE_DIRECTORY 0x10
#define FA_ATTRIBUTE_ARCHIVE 0x20
#define FA_ATTRIBUTE_LONG_NAME 0x0F

#define FA_ENTRY_SIZE 32
#define FA_ENTRY_END 0x00
#define FA_ENTRY_DELETED 0xE5

#define FA_MAX_NAME 261

typedef struct FaEntry {
    u16 longName[FA_MAX_NAME];
    u8 longNameEntries; // The entries before the main one, which have the long name
    u8 ordinal;
    u8 checksum;
    u8 _20D[1];
    s8 shortName[13];
    u8 lowerCaseFlags;
    u8 attributes;
    u8 createTimeMs;
    u16 createTime;
    u16 createDate;
    u16 accessDate;
    u16 writeTime;
    u16 writeDate;
    u32 fileSize;
    FaVolume* volume;
    u32 pathLength;
    u32 startCluster;
    u32 sector;
    u16 offset;
} FaEntry;

#define FA_FILE_USED 1
#define FA_FILE_OPEN 2
#define FA_FILE_CHANGED 4

typedef struct FaLock {
    u16 mode;
    u16 count;
    u32 waitCount;
    PF_FILE* owner;
    OSSemaphore* semaphore;
    OSSemaphore semaphoreData;
} FaLock;

// A file that is open. Each time that it opens it has a PF_FILE more.
typedef struct FaFile {
    u32 flags;
    FaChain chain;
    FaEntry entry;
    FaLock lock;
    u16 handles;
} FaFile;

typedef struct FaCursor {
    u32 position;
    u32 sector;
    u32 sectorIndex;
    u16 sectorOffset;
} FaCursor;

struct PF_FILE {
    u32 flags;
    s32 mode;
    FaFile* file;
    FaHint hint;
    s32 lastError;
    FaCursor cursor;
    u16 lockCount;
};

typedef struct FaDirectory {
    u32 flags;
    u16 handles;
    FaChain chain;
    FaEntry entry;
} FaDirectory;

typedef struct FaDirCursor {
    u32 physicalIndex; // With the long names and the deleted entries
    u32 logicalIndex;
    u32 seekIndex;
} FaDirCursor;

struct PF_DIR {
    u32 flags;
    FaDirectory* directory;
    FaHint hint;
    FaDirCursor cursor;
};

// Each thread can have its own current directory and its own current volume

typedef struct FaCurrentDir {
    u32 isUsed;
    s32 context;
    FaEntry entry;
} FaCurrentDir;

typedef struct FaVolumeClusterTable {
    u16 flags;
    u16 interval;
    u32* clusters;
    u32 maxCount;
} FaVolumeClusterTable;

typedef struct FaTailBits {
    u32 size;
    u32 ownBits[1];
    u32* bits;
} FaTailBits;

typedef struct FaCache {
    u32 mode;
    u16 tablePages;
    u16 dataPages;
    PF_CACHE_PAGE* pages;
    PF_CACHE_PAGE* table; // The last used ones, which are the first ones of the lists
    PF_CACHE_PAGE* data;
    u8 (*buffers)[FA_SECTOR_SIZE];
    u32 tableBufferSize;
    u32 dataBufferSize;
    void* owner;
} FaCache;

#define FA_MAX_OPEN_FILES 5
#define FA_MAX_OPEN_DIRS 3
#define FA_MAX_CONTEXTS 4

#define FA_VOLUME_ATTACHED 0x01
#define FA_VOLUME_PROTECTED 0x02
#define FA_VOLUME_INSERTED 0x04
#define FA_VOLUME_MOUNTED 0x08
#define FA_VOLUME_WANTS_MOUNT 0x10
#define FA_VOLUME_WANTS_UNMOUNT 0x20
#define FA_VOLUME_FORMAT_PARAM 0x40
#define FA_VOLUME_FLAG_80 0x80

#define FA_INFO_UPDATE 2
#define FA_INFO_VALID 4

#define FA_TABLES_ONE_ACTIVE 0x80
#define FA_TABLES_ACTIVE 7

struct FaVolume {
    FatLayout layout;
    u32 freeClusters;
    u32 lastFreeCluster;
    FaFile files[FA_MAX_OPEN_FILES];
    PF_FILE fileHandles[FA_MAX_OPEN_FILES];
    FaDirectory dirs[FA_MAX_OPEN_DIRS];
    PF_DIR dirHandles[FA_MAX_OPEN_DIRS];
    s32 openFiles;
    s32 openDirs;
    FaCache cache;
    s8 label[12];
    FaCurrentDir currentDirs[FA_MAX_CONTEXTS];
    FaTailBits tailBits;
    s32 lastError;
    s32 driverError;
    u32 fileConfig;
    u16 flags;
    s8 letter;
    u16 infoFlags;
    FaVolumeClusterTable clusterTable;
    FaPartition* partition;
    s32 (*callback)(s32 error);
    const u8* formatParam;
};

typedef struct FaCurrentVolume {
    u32 isUsed;
    s32 context;
    FaVolume* volume;
} FaCurrentVolume;

typedef struct FaContext {
    u32 isUsed;
    s32 id;
} FaContext;

typedef struct FaVolumeSet {
    FaCurrentVolume currentVolumes[FA_MAX_CONTEXTS];
    s32 attachedDrives;
    s32 mountedVolumes;
    u32 config;
    void* param;
    s32 lastError;
    s32 driverError;
    PF_CHARCODE charCode;
    u32 setting;
    s32 currentContext;
    FaContext contexts[FA_MAX_CONTEXTS];
    FaVolume volumes[FA_MAX_DISKS];
} FaVolumeSet;

extern FaVolumeSet gFaVolumeSet;

#define FA_CONFIG_ANY_CHARACTER 0x10000 // Names can have characters that are not valid

#define FA_UNKNOWN 0xFFFFFFFF

#define FA_ERROR_NAME 1
#define FA_ERROR_PATH 2
#define FA_ERROR_NOT_FOUND 3
#define FA_ERROR_NO_DRIVE 4
#define FA_ERROR_NO_ENTRY 5
#define FA_ERROR_FULL 6
#define FA_ERROR_FORMAT 7
#define FA_ERROR_EXISTS 8
#define FA_ERROR_NO_ACCESS 9
#define FA_ERROR_PARAM 10
#define FA_ERROR_PROTECTED 11
#define FA_ERROR_NOT_FAT32 12
#define FA_ERROR_FREE_CLUSTER 13
#define FA_ERROR_BAD_CLUSTER 14
#define FA_ERROR_TYPE 15
#define FA_ERROR_RANGE 16
#define FA_ERROR_IO 17
#define FA_ERROR_IS_OPEN 19
#define FA_ERROR_NOT_DIRECTORY 20
#define FA_ERROR_TOO_MANY_OPEN 21
#define FA_ERROR_NO_HANDLE 22
#define FA_ERROR_IS_DIRECTORY 23
#define FA_ERROR_READ_ONLY 24
#define FA_ERROR_LOCKED 25
#define FA_ERROR_INTERNAL 26
#define FA_ERROR_END 27
#define FA_ERROR_NO_SECTOR 28
#define FA_ERROR_DIRECTORY_IN_USE 28 // The current one, the root, `.` or `..`
#define FA_ERROR_NOT_EMPTY 29
#define FA_ERROR_NO_PAGE 30
#define FA_ERROR_OTHER_VOLUME 31
#define FA_ERROR_OTHER_DIRECTORY 32
#define FA_ERROR_LONG_NAME 33
#define FA_ERROR_MOUNTED 36
#define FA_ERROR_TOO_LARGE 37
#define FA_ERROR_NOT_OPEN 38
#define FA_ERROR_LOCK 39
#define FA_ERROR_DRIVER 0x1000 // The volume has the error of the driver

void FaVolumeSetLabel(FaVolume* volume, const u8* label);
void FaVolumeGetLabel(u8* label, FaVolume* volume);
s32 FaVolumeWriteLabel(FaVolume* volume, const s8* label);
void FaVolumeOnEject(FaPartition* partition);
void FaVolumeOnInsert(FaPartition* partition);
u32 FaVolumeIsInserted(FaVolume* volume);
u32 FaVolumeWantsMount(FaVolume* volume);
void FaVolumeClearWantsMount(FaVolume* volume);
u32 FaVolumeWantsUnmount(FaVolume* volume);
void FaVolumeClearWantsUnmount(FaVolume* volume);
s32 FaVolumeInitDriver(FaVolume* volume);
s32 FaVolumeFinalizeDriver(FaVolume* volume);
s32 FaVolumeMountDriver(FaVolume* volume);
s32 FaVolumeUnmountDriver(FaVolume* volume, u32 isForced);
s32 FaVolumeFormatDriver(FaVolume* volume, const u8* param);
s32 FaVolumeRead(FaVolume* volume, u8* data, u32 sector, u32 count, u32* done);
s32 FaVolumeWrite(FaVolume* volume, const u8* data, u32 sector, u32 count, u32* done);

// Cache of sectors, with separate pages for the allocation table and for the rest

#define FA_PAGE_USED 1
#define FA_PAGE_CHANGED 2
#define FA_PAGE_TABLE 4

#define FA_CACHE_WRITE_THROUGH 1
#define FA_CACHE_OWNERS 2 // The pages know which file they belong to
#define FA_CACHE_WRITE_TABLE_THROUGH 4

s32 FaCacheInitList(FaVolume* volume, PF_CACHE_PAGE** first, PF_CACHE_PAGE* pages, u8 (*buffers)[FA_SECTOR_SIZE],
                    u16 count, u32 size, u32 isTable);
PF_CACHE_PAGE* FaCacheFind(FaVolume* volume, PF_CACHE_PAGE* first, u32 sector);
u32 FaCacheFindFree(PF_CACHE_PAGE* first, PF_CACHE_PAGE** page);
s32 FaCacheFlushPage(FaVolume* volume, PF_CACHE_PAGE* page);
s32 FaCacheGetPage(FaVolume* volume, PF_CACHE_PAGE** first, u32 sector, PF_CACHE_PAGE** page, u32* isCached);
s32 FaCacheRead(FaVolume* volume, PF_CACHE_PAGE** first, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner);
s32 FaCacheReadToWrite(FaVolume* volume, PF_CACHE_PAGE** first, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner);
s32 FaCacheReadSectors(FaVolume* volume, PF_CACHE_PAGE** first, u8* data, u32 sector, u32 count, u32* done);
s32 FaCacheWrite(FaVolume* volume, PF_CACHE_PAGE** first, PF_CACHE_PAGE* page, u32 hasOwner);
s32 FaCacheWriteSector(FaVolume* volume, PF_CACHE_PAGE** first, const u8* data, u32 sector);
s32 FaCacheWriteSectors(FaVolume* volume, PF_CACHE_PAGE** first, const u8* data, u32 sector, u32 count, u32* done);
s32 FaCacheFlushList(FaVolume* volume, PF_CACHE_PAGE* first);
void FaCacheSet(FaVolume* volume, PF_CACHE_PAGE* pages, u8 (*buffers)[FA_SECTOR_SIZE], u16 tablePages, u16 dataPages);
void FaCacheSetTableBufferSize(FaVolume* volume, u32 size);
void FaCacheSetDataBufferSize(FaVolume* volume, u32 size);
s32 FaCacheInit(FaVolume* volume);
s32 FaCacheStartWriteThrough(FaVolume* volume);
s32 FaCacheStopWriteThrough(FaVolume* volume);
s32 FaCacheGetTablePage(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32* isCached);
s32 FaCacheGetDataPage(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32* isCached);
void FaCacheFreeTablePage(FaVolume* volume, PF_CACHE_PAGE* page);
void FaCacheFreeDataPage(FaVolume* volume, PF_CACHE_PAGE* page);
s32 FaCacheReadTable(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page);
s32 FaCacheReadData(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner);
s32 FaCacheReadDataToWrite(FaVolume* volume, u32 sector, PF_CACHE_PAGE** page, u32 hasOwner);
s32 FaCacheReadDataSectors(FaVolume* volume, u8* data, u32 sector, u32 count, u32* done);
s32 FaCacheWriteTable(FaVolume* volume, PF_CACHE_PAGE* page);
s32 FaCacheWriteData(FaVolume* volume, PF_CACHE_PAGE* page, u32 hasOwner);
s32 FaCacheWriteTableSector(FaVolume* volume, const u8* data, u32 sector);
s32 FaCacheWriteDataSectors(FaVolume* volume, const u8* data, u32 sector, u32 count, u32* done);
PF_CACHE_PAGE* FaCacheFindData(FaVolume* volume, u32 sector);
s32 FaCacheFlushTable(FaVolume* volume);
s32 FaCacheFlushData(FaVolume* volume);
s32 FaCacheFlushOwner(FaVolume* volume, void* owner);
s32 FaCacheFlush(FaVolume* volume);
void FaCacheFree(FaVolume* volume);

// Sectors, through the cache

s32 FaSectorReadTable(FaVolume* volume, u8* data, u32 sector, u16 offset, u16 size);
s32 FaSectorReadData(FaVolume* volume, u8* data, u32 sector, u32 offset, u32 size, u32* doneSize, u32 hasOwner);
s32 FaSectorWriteTable(FaVolume* volume, const u8* data, u32 sector, u16 offset, u16 size);
s32 FaSectorWriteData(FaVolume* volume, const u8* data, u32 sector, u32 offset, u32 size, u32* doneSize, u32 hasOwner);

// The allocation table: for each cluster, which one comes next in the chain. The functions with a page read and write
// the sectors of the table in it, and leave to the caller to write the last one.

s32 Fat12Read(FaVolume* volume, u16 cluster, u32* value);
s32 Fat12Write(FaVolume* volume, u16 cluster, u16 value);
s32 Fat12WriteInPage(FaVolume* volume, u16 cluster, u16 value, PF_CACHE_PAGE* page);
s32 Fat12ReadInPage(FaVolume* volume, u16 cluster, u32* value, PF_CACHE_PAGE* page);
s32 Fat16Read(FaVolume* volume, u32 cluster, u32* value);
s32 Fat16Write(FaVolume* volume, u32 cluster, u32 value);
s32 Fat16WriteInPage(FaVolume* volume, u32 cluster, u32 value, PF_CACHE_PAGE* page);
s32 Fat16ReadInPage(FaVolume* volume, u32 cluster, u32* value, PF_CACHE_PAGE* page);
s32 Fat32Read(FaVolume* volume, u32 cluster, u32* value);
s32 Fat32Write(FaVolume* volume, u32 cluster, u32 value);
s32 Fat32WriteInPage(FaVolume* volume, u32 cluster, u32 value, PF_CACHE_PAGE* page);
s32 Fat32ReadInPage(FaVolume* volume, u32 cluster, u32* value, PF_CACHE_PAGE* page);

// What the callback of the volume can answer to an error of the driver
#define FA_RETRY 0
#define FA_RETRY_NEXT_TABLE 1

// The option of a page to write its sector in all the tables before it loads another one
#define FA_PAGE_WRITE_ALL 1

typedef enum FaWalk {
    FA_WALK_FIND,
    FA_WALK_EXTEND, // One cluster more if the chain ends before
    FA_WALK_APPEND,
} FaWalk;

#define FA_FIRST_CLUSTER 2
#define FA_CLUSTER_ROOT 1 // Of the start of a chain: the root, which in FAT12 and FAT16 has no clusters

s32 FaTableLoadPage(FaVolume* volume, PF_CACHE_PAGE* page, u32 cluster);
s32 FaTableFindFree(FaVolume* volume, u32 from, u32 to, u32 count, u32* start, u32* last);
s32 FaClusterClear(FaVolume* volume, u32 cluster);
s32 FaChainFindSaved(FaChain* chain, u32 index, u32* cluster, u32* isFound);
s32 FaChainFindSavedInPage(FaChain* chain, u32 index, u32* cluster, u32* isFound, PF_CACHE_PAGE* page);
s32 FaChainRead(FaChain* chain, u32 cluster, u32 index, u32* next, u32* isSaved);
s32 FaChainReadInPage(FaChain* chain, u32 cluster, u32 index, u32* next, u32* isSaved, PF_CACHE_PAGE* page);
s32 FaChainWrite(FaChain* chain, u32 cluster, u32 index, u32 next, u32 isSaved);
s32 FaChainWriteInPage(FaChain* chain, u32 cluster, u32 index, u32 next, u32 isSaved, PF_CACHE_PAGE* page);
s32 FaChainCreate(FaChain* chain, u32 count, u32 index, u32* start, u32* last, u32 isCleared);
s32 FaChainWalk(FaChain* chain, u32 index, u32 mode, u32 count, u32* start, u32* last);
s32 FaChainCountContinuous(FaChain* chain, u32 cluster, u32 index, u32 size, u32* sectors);
s32 FaChainCountFrom(FaChain* chain, u32 cluster, u32 index, u32 size, u32* count);
s32 FaChainGetCluster(FaChain* chain, u32 index, u32 canExtend, u32* cluster);
s32 FaChainAppend(FaChain* chain, u32 index, u32 count, u32* cluster);
s32 FaChainGetSectorWithMode(FaChain* chain, u32 sectorIndex, u32 mode, u32 size, u32* sector);
s32 FaChainGetSector(FaChain* chain, u32 sectorIndex, u32 canExtend, u32* sector);
s32 FaChainAppendSectors(FaChain* chain, u32 sectorIndex, u32 size, u32* sector);
s32 FaChainGetSectors(FaChain* chain, u32 sectorIndex, u32 size, u32* sector, u32* count);
s32 FaChainCountClusters(FaChain* chain, u32 size, u32* count);
s32 FaTableCountFree(FaVolume* volume, u32* count);
s32 FaChainFree(FaChain* chain, u32 cluster, u32 index, u32 size);
s32 FaTableFindPrevious(FaVolume* volume, u32 start, u32 cluster, u32* previous);
s32 FaTableClear(FaVolume* volume);
s32 FaTableMakeRoot(FaVolume* volume);
s32 FaTableWriteInfo(FaVolume* volume);
void FaHintInit(FaHint* hint);
s32 FaChainTrace(FaChain* chain, u32 start, u32 size, u32* last, u32* next);
s32 FaTableWrite(FaVolume* volume, u32 cluster, u32 value);
s32 FaTableRead(FaVolume* volume, u32 cluster, u32* value);
s32 FaChainCreateContinuous(FaChain* chain, u32 size, u32* start, u32* last, u32* doneSize);
s32 FaChainReset(FaChain* chain, u32* start);
s32 FaChainInit(FaChain* chain, FaHint* hint, FaVolume* volume, u32* start);
s32 FaChainFinalize(FaChain* chain);
u32 FaTableGetEndMark(FaVolume* volume);

// Walks the entries of a directory
typedef struct FaIterator {
    u32 index;
    FaVolume* volume;
    FaChain chain;
    u32 sectorIndex;
    u32 sector;
    u16 offset;
    u16 offsetMask;
    u8 data[FA_ENTRY_SIZE];
    u8 entriesShift;
} FaIterator;

// Changes of the clusters of a file

void FaFileSaveLastAccess(PF_FILE* file, u32 sector);
s32 FaFileAppendClusters(PF_FILE* file, u32 size, u32* doneSize);
s32 FaFileFreeUnused(PF_FILE* file);
s32 FaFileGetUnusedSize(PF_FILE* file, u32* size);
s32 FaChainJoin(FaIterator* dst, FaIterator* src, FaEntry* dstEntry, FaEntry* srcEntry);
s32 FaChainDivide(FaIterator* iterator, FaIterator* newIterator, FaEntry* entry, FaEntry* newEntry, u32 size);
s32 FaChainInsert(FaIterator* iterator, FaEntry* entry, u32 index, u32 count, u32* inserted);
s32 FaChainDelete(FaIterator* iterator, FaEntry* entry, u32 index, u32 count, u32* deleted);

// Entries of a directory

#define FA_OFFSET_ATTRIBUTES 11
#define FA_OFFSET_CASE 12

#define FA_ENTRY_E5 0x05 // For a name that starts with 0xE5
#define FA_LAST_LONG_ENTRY 0x40
#define FA_LONG_ENTRY_CHARS 13
#define FA_MAX_ENTRIES 999999

// A short name has only capital letters. With these the long name is the same one with small letters.
#define FA_CASE_NAME 0x08
#define FA_CASE_EXTENSION 0x10
#define FA_CASE (FA_CASE_NAME | FA_CASE_EXTENSION)

// Of a search: without the last one an entry needs only one of the required attributes
#define FA_ATTRIBUTE_NONE 0x40
#define FA_ATTRIBUTE_ANY 0x7F
#define FA_ATTRIBUTE_ALL 0x80

s32 FaEntryIsDifferent(FaEntry* entry, const u8* data, FaString* pattern, u8 attributes, u8 required, u8 excluded,
                       u32* skipped);
s32 FaEntryReadIfMatches(FaEntry* entry, FaIterator* iterator, FaString* pattern, u8 required, u8 excluded,
                         u32* skipped);
s32 FaEntryMarkTails(FaChain* chain, u32 firstTail, const s8* name, u32* bits);
s32 FaEntryFindFreeTail(FaEntry* directory, const s8* name, u32* tail);
u8 FaEntryGetChecksum(FaEntry* entry);
void FaEntryReadShortName(FaEntry* entry, const u8* data);
void FaEntryReadFields(FaEntry* entry, const u8* data);
void FaEntryWriteFields(u8* data, const FaEntry* entry);
s32 FaEntryReadLongName(FaEntry* entry, const u8* data);
void FaEntryWriteLongName(u8* data, FaEntry* entry, u8 ordinal, u8 checksum, u32 isLast);
s32 FaEntryFindPosition(FaChain* chain, FaEntry* entry, u32 index, FaString* pattern, u8 required, u8 excluded,
                        u32* skippedEntries, u32* position);
s32 FaEntryFind(FaChain* chain, FaEntry* entry, u32 index, FaString* pattern, u8 required, u8 excluded);
s32 FaEntryAllocatePosition(FaEntry* entry, u8 count, FaChain* chain, u32* nextSectors, FaString* name, u32* position);
s32 FaEntryAllocate(FaEntry* entry, u8 count, FaChain* chain, u32* nextSectors, FaString* name);
s32 FaEntryGetRoot(FaVolume* volume, FaEntry* entry);
s32 FaVolumeMakeRoot(FaVolume* volume);
s32 FaEntryUpdate(FaEntry* entry, u32 isChanged);
s32 FaEntrySetTail(FaEntry* directory, s8* name);
s32 FaEntryRemove(FaEntry* entry, FaIterator* iterator);
u8 FaGetEntryTime(u16* date, u16* time);

s32 FaIteratorUpdate(FaIterator* iterator, u32 canExtend);
s32 FaIteratorSearch(FaIterator* iterator, FaEntry* entry, FaString* pattern, u8 required, u8 excluded, u32* isFound);
s32 FaPathLookUp(FaIterator* iterator, FaEntry* entry, FaVolume* volume, FaString* path, u32 isPattern, u32 isParent);
s32 FaIteratorInit(FaIterator* iterator, u32 index);
u32 FaIteratorIsAtEnd(FaIterator* iterator);
s32 FaIteratorMoveTo(FaIterator* iterator, u32 index, u32 canExtend);
s32 FaIteratorNext(FaIterator* iterator, u32 canExtend);
s32 FaEntryIsInside(FaEntry* entry, u32 cluster, u32* isInside);
s32 FaIteratorPrevious(FaIterator* iterator, u32 canExtend);
s32 FaIteratorFindCluster(FaIterator* iterator, FaEntry* entry, u32 cluster, u32* isFound);
s32 FaIteratorFindPath(FaIterator* iterator, FaEntry* entry, FaString* path, u8 required, u8 excluded, u32* isFound);
s32 FaIteratorFind(FaIterator* iterator, FaEntry* entry, FaString* pattern, u8 required, u8 excluded, u32* isFound);
s32 FaPathGetEntry(FaIterator* iterator, FaEntry* entry, FaVolume* volume, FaString* path, u32 isParent);
s32 FaPathGetParent(FaIterator* iterator, FaEntry* entry, FaVolume* volume, FaString* path);
s32 FaIteratorGetEntry(FaIterator* iterator, FaEntry* entry);
s32 FaIteratorGetLongName(FaIterator* iterator, FaEntry* entry);

// Paths and names. When the programs give the names in Unicode, a short name that is not the real one has the index of
// its entry: the bytes 1 and 2, and six digits.

s32 FaPathCompareLong(const u16* name, FaString* pattern);
s32 FaPathCompareShort(const s8* name, FaString* pattern, u32 isShortSearch);
s32 FaPathCompareTail(const s8* name, const s8* pattern);
void FaPathStart(FaString* name, const s8* path, u32 encoding);
s32 FaPathNext(FaString* name, u32 isPattern);
s32 FaPathSplit(FaString* path, FaString* directory, FaString* name);
s32 FaPathSplitPattern(FaString* path, FaString* directory, FaString* pattern);
FaVolume* FaPathGetVolume(FaString* path);
u32 FaPathMatch(const s8* name, FaString* pattern, u32 isLong);
s32 FaPathWriteShortName(u8* data, const s8* name, u8 attributes);
s32 FaPathReadShortName(s8* name, const u8* data, u8 attributes);
void FaPathRestoreCase(const s8* shortName, s8* longName, u8 caseFlags);
u32 FaPathGetShortLength(const s8* name);
u32 FaPathGetLongLength(const u16* name);
s32 FaPathToNarrow(s8* dst, const u16* src);
s32 FaPathToUnicode(u16* dst, const s8* src);
u32 FaPathMakeShortName(s8* shortName, FaString* name);
s32 FaPathSetTail(s8* name, u32 number);
void FaPathCopyPattern(s8* narrow, u16* unicode, FaString* pattern);
u32 FaPathHasIndex(FaString* name);
u32 FaPathGetIndexLength(FaString* name, u32 position, u32 isPattern);
u32 FaPathGetIndex(FaString* name, u32* index);
s32 FaPathSetIndex(s8* name, u32 index);

// Volumes and system

s32 FaVolumeSetInit(u32 config, void* param);
FaVolume* FaVolumeGetCurrent(void);
void FaVolumeSetCurrent(FaVolume* volume);
FaVolume* FaVolumeFromLetter(s8 letter);
s32 FaVolumeCheckRead(FaVolume* volume);
s32 FaVolumeCheckWrite(FaVolume* volume);
s32 FaVolumeIsCurrentDir(FaVolume* volume, u32 cluster);
s32 FaVolumeSetCurrentDir(FaVolume* volume, FaEntry* entry);
s32 FaVolumeGetCurrentDir(FaVolume* volume, FaEntry* entry);
s32 FaFileSystemInit(u32 config, void* param);
void FaCursorMoveToEnd(PF_FILE* file);
void FaCursorMoveToClusterEnd(PF_FILE* file, u32 position);

typedef struct FaDate {
    u32 year;
    u32 month;
    u32 day;
} FaDate;

typedef struct FaTime {
    u32 hour;
    u32 minute;
    u32 second;
    u32 millisecond;
} FaTime;

s32 FaSystemGetContext(s32* context);
void FaSystemInit(void);
void FaSystemGetTime(FaDate* date, FaTime* time);

// Directories and searches

#define FA_SEARCH_NARROW 1
#define FA_SEARCH_UNICODE 2

struct PF_DTA {
    PF_FILE* file;
    PF_DIR* directory;
    FaVolume* volume;
    u32 startCluster;
    u32 index;
    u32 status;
    u8 longNameEntries;
    u8 ordinal;
    u8 checksum;
    u8 required; // The attributes
    s8 pattern[520];
    u16 writeTime;
    u16 writeDate;
    u32 fileSize;
    u8 attributes;
    s8 shortName[13];
    s8 longName[522];
    u16 widePattern[260];
    u16 wideShortName[13];
    u16 wideLongName[261];
};

// What PFDIR_fsexec does with the entry that the search found
#define FA_EXEC_REMOVE 0x01
#define FA_EXEC_CHMOD 0x06
#define FA_EXEC_OPEN 0x10
#define FA_EXEC_OPEN_DIRECTORY 0x20
#define FA_EXEC_BY_INDEX 0x80000000 // Without a look at the names

s32 FaDirIsEmpty(FaIterator* iterator, u32* isEmpty);
FaDirectory* FaDirGet(FaVolume* volume, FaEntry* entry);
s32 FaDirOpenEntry(FaEntry* entry, FaIterator* iterator, PF_DIR** dir);
s32 FaDirDoOpen(FaVolume* volume, FaString* path, PF_DIR** dir);
s32 FaDirDoRead(PF_DIR* dir, PF_DIRENT* result);
s32 FaDirDoCreate(FaVolume* volume, FaString* path, u32 mode, PF_DTA* dta);
s32 FaDirDoChange(FaVolume* volume, FaString* path);
s32 FaDirDoChmod(FaVolume* volume, FaString* path, u8 attributes);
s32 FaDirDoRemove(FaVolume* volume, FaString* path);
s32 FaDirDoGetStat(FaVolume* volume, FaString* path, PF_STAT* stat);
s32 FaDirDoRename(FaVolume* volume, FaString* path, FaString* newPath);
s32 FaDirDoMove(FaVolume* volume, FaString* path, FaString* newPath);
s32 FaSearchDoNext(PF_DTA* dta);
s32 FaSearchDoFirst(FaVolume* volume, FaString* path, u8 required, PF_DTA* dta);
s32 FaSearchChmod(PF_DTA* dta, FaEntry* entry, u32 mode, u8 attributes);
s32 FaSearchRemove(PF_DTA* dta, FaEntry* entry, FaIterator* iterator);
s32 FaSearchOpen(PF_DTA* dta, FaEntry* entry, FaIterator* iterator, u32 mode, u8 openMode);
s32 FaSearchOpenDir(PF_DTA* dta, FaEntry* entry, FaIterator* iterator, u32 mode);
s32 FaSearchDoExec(PF_DTA* dta, u32 mode, u8 param);
void FaDirFinalizeAll(FaVolume* volume);
s32 FaSearchFirst(FaString* path, u8 required, PF_DTA* dta);
s32 FaDirGetStat(FaString* path, PF_STAT* stat);
s32 FaDirRename(FaString* path, FaString* newPath);
s32 FaDirMove(FaString* path, FaString* newPath);
s32 FaDirOpen(FaString* path, PF_DIR** dir);
s32 FaDirRemove(FaString* path);
s32 FaDirMake(FaString* path);
s32 FaDirCreate(FaString* path, u32 mode, PF_DTA* dta);
s32 FaDirChange(FaString* path);
s32 FaDirChmodFile(FaString* path, u8 attributes);
s32 FaDirChmod(FaString* path, u8 attributes);

// Files

#define FA_OPEN_WRITE 0x01 // Without what it has
#define FA_OPEN_READ 0x02
#define FA_OPEN_APPEND 0x04
#define FA_OPEN_UPDATE 0x08 // With reads and writes
#define FA_OPEN_NEW 0x10

#define FA_LOCK_SHARED 1
#define FA_LOCK_EXCLUSIVE 2
#define FA_LOCK_MASK 3
#define FA_LOCK_NO_WAIT 8

s32 FaFileDoCombine(FaVolume* volume, FaString* path, FaString* addedPath);
s32 FaFileDoDivide(FaVolume* volume, FaString* path, FaString* newPath, u32 offset);
s32 FaFileDoInsert(FaVolume* volume, FaString* path, u32 index, u32 count, u32* inserted);
s32 FaFileDoDelete(FaVolume* volume, FaString* path, u32 index, u32 count, u32* deleted);
s32 FaFileDoAppend(PF_FILE* file, u32 size, u32* appended);
s32 FaFileDoLock(PF_FILE* file, u32 mode);
s32 FaFileOpenEntry(FaEntry* entry, FaIterator* iterator, u32 mode, PF_FILE** file);
u32 FaFileIsOpen(FaEntry* entry);
void FaFileFinalizeAll(FaVolume* volume);
s32 FaFileRemove(FaString* path);
s32 FaFileOpen(FaString* path, s32 mode, PF_FILE** file);
s32 FaFileCombine(FaString* path, FaString* addedPath);
s32 FaFileDivide(FaString* path, FaString* newPath, u32 offset);
s32 FaFileInsert(FaString* path, u32 index, u32 count, u32* inserted);
s32 FaFileDelete(FaString* path, u32 index, u32 count, u32* deleted);

void FaFileLockInit(void);
s32 FaFileLock(PF_FILE* file, PF_FILE* owner);
s32 FaFileUnlock(PF_FILE* file);

// More of the volumes

s32 FaVolumeDoMount(FaVolume* volume);
s32 FaVolumeDoUnmount(FaVolume* volume, u32 isForced);
s32 FaVolumeDoFormat(FaVolume* volume, const u8* param);
s32 FaVolumeDoSetName(FaVolume* volume, const s8* name);
s32 FaVolumeDoGetName(FaVolume* volume, PF_VOL_INF* info);
s32 FaVolumeDoRemoveName(FaVolume* volume);
s32 FaVolumeSetName(s8 drive, FaString* name);
s32 FaVolumeAttach(FADrvTbl* drive, const char* nandPath, u32 nandSize);

s32 FaCp932ToUnicode(const s8* src, u16* dst);
s32 FaCp932FromUnicode(const u16* src, s8* dst);
s32 FaCp932GetWidth(const s8* text);
u32 FaCp932IsWide(s8 c, u32 byte);
s32 FaCp932GetUnicodeWidth(const u16* text);
u32 FaCp932IsUnicodeWide(u16 c, u32 index);

s32 FaNandRegisterFile(const s8* path, u32 size);

#ifdef __cplusplus
}
#endif

#endif
