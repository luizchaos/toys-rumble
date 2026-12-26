#include "game/io/l10n_files.h"
#include "game/io/CPath.h"
#include "game/text/Format.h"
#include "game/text/Locale.h"
#include <map>
#include <set>
#include <string.h>

#define FOLDER_COUNT 3
#define DEFAULT_ROOT "5:"
#define ARCHIVE_EXTENSION ".arc"

const char* KeepPath(const std::string& path);

namespace {

struct LessConstChar {
    bool operator()(const char* a, const char* b) const { return strcmp(a, b) < 0; }
};

// The files that have the same name in different folders
struct CL10NFileSet {
    CL10NFileSet() : count(0) { paths[0] = NULL; }

    bool Add(std::tr1::shared_ptr<FileList> files, std::tr1::shared_ptr<CFileData> file) {
        if (!file || !file->IsLoaded()) {
            return false;
        }
        paths[count] = KeepPath(file->GetPath());
        ++count;
        paths[count] = NULL;
        files->push_back(file);
        return true;
    }

    u32 count;
    const char* paths[FOLDER_COUNT + 1];
};

typedef std::set<std::string> PathSet;
typedef std::map<const char*, CL10NFileSet, LessConstChar> FileSetMap;
typedef std::map<const char*, const char*, LessConstChar> PathMap;

std::tr1::shared_ptr<PathSet> spPaths; // The other maps have pointers to these
std::tr1::shared_ptr<FileSetMap> spFiles;
std::tr1::shared_ptr<PathMap> spFirstPaths;

} // namespace

// Returns a copy of the path that is always valid
const char* KeepPath(const std::string& path) {
    return spPaths->insert(path).first->c_str();
}

std::string JoinNames(const std::list<std::string>& names) {
    if (names.empty()) {
        return std::string();
    }
    return CPath(CPath::DEVICE_DVD, names).ToString(false).substr(1); // Without the first "/"
}

// Returns the path of the archive, or NULL if there is no archive in the path. `inner` receives the rest of the path.
const char* SplitArchivePath(const char* path, std::string& inner) {
    CPath wholePath;
    wholePath.AddNames(path);
    std::list<std::string> names(wholePath.GetNames());
    std::list<std::string> innerNames;
    while (!names.empty()) {
        const std::string& name = names.back();
        if (name.size() > 4 && strcmp(name.c_str() + name.size() - 4, ARCHIVE_EXTENSION) == 0) {
            inner = JoinNames(innerNames);
            return KeepPath(JoinNames(names));
        }
        innerNames.push_front(name);
        names.pop_back();
    }
    return NULL;
}

void InitLocalizedFiles() {
    spPaths.reset(new PathSet);
    spFiles.reset(new FileSetMap);
    spFirstPaths.reset(new PathMap);
}

void ShutdownLocalizedFiles() {
    spPaths.reset();
    spFiles.reset();
    spFirstPaths.reset();
}

inline std::tr1::shared_ptr<FileList> LoadKnownFiles(const FileRequest* requests, u32 count, int background) {
    return LoadFiles(requests, count, background);
}

std::tr1::shared_ptr<FileList> LoadLocalizedFiles(const char* const** paths, const char* path, u32 flags,
                                                  int background, const char* root) {
    path = KeepPath(path);
    FileSetMap& knownFiles = *spFiles;
    FileSetMap::iterator found = knownFiles.find(path);
    std::tr1::shared_ptr<FileList> files;
    if (found != knownFiles.end()) {
        FileRequest requests[FOLDER_COUNT];
        const CL10NFileSet& known = found->second;
        for (u32 i = 0; i < known.count; ++i) {
            requests[i].path = known.paths[i];
            requests[i].flags = flags;
        }
        files = LoadKnownFiles(requests, known.count, background);
    } else {
        if (root == NULL) {
            root = DEFAULT_ROOT;
        }
        std::string languagePath = FormatString("%s/%s/%s", root, GetGameLocale(), path);
        std::string regionPath = FormatString("%s/%s/%s", root, GetRegionName(GetGameRegion()), path);
        std::string commonPath = FormatString("%s/%s", root, path);
        files.reset(new LoadedFileData);
        CL10NFileSet newFiles;
        newFiles.Add(files, LoadResourceFile(languagePath.c_str(), flags, background));
        newFiles.Add(files, LoadResourceFile(regionPath.c_str(), flags, background));
        if ((flags & FILE_FLAG_OPTIONAL) != 0 || newFiles.count != 0) {
            newFiles.Add(files, LoadResourceFile(commonPath.c_str(), flags, background));
        } else {
            newFiles.Add(files, LoadFile(commonPath.c_str(), flags, background));
        }
        found = spFiles->insert(FileSetMap::value_type(path, newFiles)).first;
        // The original compares the pointers
        if (root == DEFAULT_ROOT && strcmp(path, "game2d.arc") == 0) {
            gCommonLayoutPaths = found->second.paths;
        }
    }
    if (paths != NULL) {
        *paths = found->second.paths;
    }
    if (files && files->empty()) {
        return NULL;
    }
    return files;
}

std::tr1::shared_ptr<CFileData> LoadLocalizedFile(const char* path, u32 flags, int background, const char* root) {
    path = KeepPath(path);
    PathMap::iterator found = spFirstPaths->find(path);
    std::tr1::shared_ptr<CFileData> file;
    if (found != spFirstPaths->end()) {
        file = LoadFile(found->second, flags, background);
        return file;
    }

    std::string candidates[FOLDER_COUNT];
    std::string inner;
    const char* archivePath = SplitArchivePath(path, inner);
    int count;
    if (archivePath != NULL) {
        const char* const* archivePaths;
        std::tr1::shared_ptr<FileList> archives =
            LoadLocalizedFiles(&archivePaths, archivePath, flags, background, root);
        if (!archives) {
            return NULL;
        }
        if (inner.size() == 0) {
            return archives->front();
        }
        count = 0;
        int i = 0;
        while (archivePaths[i] != NULL) {
            candidates[count] = archivePaths[i] + ("/" + inner);
            ++i;
            ++count;
        }
    } else {
        if (root == NULL) {
            root = DEFAULT_ROOT;
        }
        candidates[0] = FormatString("%s/%s/%s", root, GetGameLocale(), path);
        candidates[1] = FormatString("%s/%s/%s", root, GetRegionName(GetGameRegion()), path);
        candidates[2] = FormatString("%s/%s", root, path);
        count = FOLDER_COUNT;
    }

    for (int i = 0;; ++i) {
        // Only the last one shows an error when it does not exist
        if (i == count - 1) {
            (*spFirstPaths)[path] = KeepPath(candidates[i]);
            file = LoadFile(candidates[i].c_str(), flags, background);
            return file;
        }
        file = LoadResourceFile(candidates[i].c_str(), flags, background);
        if (file && file->IsLoaded()) {
            (*spFirstPaths)[path] = KeepPath(candidates[i]);
            return file;
        }
    }
}
