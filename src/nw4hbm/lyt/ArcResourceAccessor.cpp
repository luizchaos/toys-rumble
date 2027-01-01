#include "nw4hbm/lyt.h"

#include <string.h>

extern "C" int stricmp(const char* a, const char* b);

namespace {

const s32 ENTRY_NONE = -1;

// Looks in the current directory and in the ones inside it
s32 FindNameResource(ARCHandle* archive, const char* name) {
    s32 entry = ENTRY_NONE;
    ARCDir directory;
    ARCDirEntry item;
    ARCOpenDir(archive, ".", &directory);
    while (ARCReadDir(&directory, &item)) {
        if (item.isDir) {
            ARCChangeDir(archive, item.name);
            entry = FindNameResource(archive, name);
            ARCChangeDir(archive, "..");
            if (entry != ENTRY_NONE) {
                break;
            }
        } else if (stricmp(name, item.name) == 0) {
            entry = item.entryNum;
            break;
        }
    }
    ARCCloseDir(&directory);
    return entry;
}

// The files of each type are in a directory with the name of the type
void* GetResourceSub(ARCHandle* archive, const char* rootDirectory, u32 type, const char* name, u32* size) {
    s32 entry = ENTRY_NONE;
    if (ARCConvertPathToEntrynum(archive, rootDirectory) != ENTRY_NONE && ARCChangeDir(archive, rootDirectory)) {
        if (type == 0) {
            entry = FindNameResource(archive, name);
        } else {
            char directory[5];
            directory[0] = type >> 24;
            directory[1] = type >> 16;
            directory[2] = type >> 8;
            directory[3] = type;
            directory[4] = '\0';
            if (ARCConvertPathToEntrynum(archive, directory) != ENTRY_NONE && ARCChangeDir(archive, directory)) {
                entry = ARCConvertPathToEntrynum(archive, name);
                ARCChangeDir(archive, "..");
            }
        }
        ARCChangeDir(archive, "..");
    }
    if (entry != ENTRY_NONE) {
        ARCFileInfo file;
        ARCFastOpen(archive, entry, &file);
        void* resource = ARCGetStartAddrInMem(&file);
        if (size != NULL) {
            *size = ARCGetLength(&file);
        }
        ARCClose(&file);
        return resource;
    }
    return NULL;
}

} // namespace

namespace nw4hbm {
namespace lyt {

namespace detail {

inline ut::Font* FindFont(ut::LinkList<FontRefLink, 0>* fonts, const char* name) {
    for (ut::LinkList<FontRefLink, 0>::Iterator it = fonts->GetBeginIter(); it != fonts->GetEndIter(); ++it) {
        if (strcmp(name, it->GetFontName()) == 0) {
            return it->GetFont();
        }
    }
    return NULL;
}

} // namespace detail

ArcResourceAccessor::ArcResourceAccessor() : archive_(NULL) {}

bool ArcResourceAccessor::Attach(void* archive, const char* rootDirectory) {
    if (!ARCInitHandle(archive, &handle_)) {
        return false;
    }
    archive_ = archive;
    strncpy(rootDirectory_, rootDirectory, sizeof(rootDirectory_) - 1);
    rootDirectory_[sizeof(rootDirectory_) - 1] = '\0';
    return true;
}

void* ArcResourceAccessor::GetResource(u32 type, const char* name, u32* size) {
    return GetResourceSub(&handle_, rootDirectory_, type, name, size);
}

bool ArcResourceLink::Set(void* archive, const char* rootDirectory) {
    if (!ARCInitHandle(archive, &handle_)) {
        return false;
    }
    strncpy(rootDirectory_, rootDirectory, sizeof(rootDirectory_) - 1);
    rootDirectory_[sizeof(rootDirectory_) - 1] = '\0';
    return true;
}

ut::Font* ArcResourceAccessor::GetFont(const char* name) {
    return detail::FindFont(&fonts_, name);
}

MultiArcResourceAccessor::MultiArcResourceAccessor() {}

MultiArcResourceAccessor::~MultiArcResourceAccessor() {
    archives_.Clear();
}

void MultiArcResourceAccessor::Attach(ArcResourceLink* archive) {
    archives_.PushBack(archive);
}

void* MultiArcResourceAccessor::GetResource(u32 type, const char* name, u32* size) {
    for (ut::LinkList<ArcResourceLink, 0>::Iterator it = archives_.GetBeginIter(); it != archives_.GetEndIter(); ++it) {
        void* resource = GetResourceSub(it->GetArcHandle(), it->GetResRootDir(), type, name, size);
        if (resource != NULL) {
            return resource;
        }
    }
    return NULL;
}

ut::Font* MultiArcResourceAccessor::GetFont(const char* name) {
    return detail::FindFont(&fonts_, name);
}

} // namespace lyt
} // namespace nw4hbm
