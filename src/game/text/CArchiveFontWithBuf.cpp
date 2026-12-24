#include "game/text/CArchiveFontWithBuf.h"

#include "game/core/Memory.h"
#include "game/io/CFileData.h"

CArchiveFontWithBuf::CArchiveFontWithBuf() {}

CArchiveFontWithBuf::~CArchiveFontWithBuf() {
    if (buffer_.get() != NULL) {
        Destroy();
    }
}

bool CArchiveFontWithBuf::Load(const char* path, bool background) {
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path, FILE_FLAG_TOP_DOWN, background);
    if (!file || !file->IsLoaded()) {
        return false;
    }

    u32 size = GetRequireBufferSize(file->GetData());
    buffer_.reset(static_cast<u8*>(Memory::AllocFromMEM2(size, 32)), Memory::Free);
    if (Construct(buffer_.get(), size, file->GetData())) {
        return true;
    }
    buffer_.reset();
    return false;
}
