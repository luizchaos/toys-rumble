#include "game/text/CResFont.h"

bool CResFont::Load(const char* path, bool background) {
    RemoveResource();
    file_ = LoadResourceFile(path, FILE_FLAG_TOP_DOWN, background);
    if (!file_ || !file_->IsLoaded()) {
        return false;
    }
    SetResource(file_->GetData());
    return true;
}
