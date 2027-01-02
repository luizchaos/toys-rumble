#ifndef GAME_IO_L10N_FILES_H
#define GAME_IO_L10N_FILES_H

#include "game/io/CFileData.h"
#include <memory>

// The files of the game are in 3 folders: one for each language of each region, like "5:/en_US", one for each region,
// like "5:/USA", and one for all, "5:". The game asks for a path without the folder. The other folder in the start of
// the path, `root`, is optional. These functions remember where the files are, to not look for them again.

void InitLocalizedFiles();
void ShutdownLocalizedFiles();

// Files with their folders
std::tr1::shared_ptr<FileList> LoadKnownFiles(const FileRequest* requests, u32 count, int background);

// Loads the file from all the folders that have it, in the order above. `paths` can be NULL. It receives the paths of
// the files, with a NULL at the end.
std::tr1::shared_ptr<FileList> LoadLocalizedFiles(const char* const** paths, const char* path, u32 flags,
                                                  int background, const char* root);

inline std::tr1::shared_ptr<FileList> LoadOptionalLocalizedFiles(const char* const** paths, const char* path,
                                                                 u32 flags, int background, const char* root) {
    return LoadLocalizedFiles(paths, path, flags | FILE_FLAG_OPTIONAL, background, root);
}

// Loads the first file of the folders. `path` can have an archive: "a/b.arc/c" is the file "c" of "a/b.arc".
std::tr1::shared_ptr<CFileData> LoadLocalizedFile(const char* path, u32 flags, int background, const char* root);
inline std::tr1::shared_ptr<CFileData> LoadOptionalLocalizedFile(const char* path, u32 flags, int background,
                                                                 const char* root) {
    return LoadLocalizedFile(path, flags | FILE_FLAG_OPTIONAL, background, root);
}

// The paths of the archives with the screens that the whole game uses
extern const char* const* gCommonLayoutPaths;

#endif
