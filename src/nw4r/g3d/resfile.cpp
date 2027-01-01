#include "nw4r/g3d_res.h"

namespace nw4r {
namespace g3d {

namespace {

struct KindName {
    u32 length;
    char text[32 - sizeof(u32)];
};

#define KIND_NAME(variable, text) KindName variable __attribute__((aligned(32))) = {sizeof(text) - 1, text}

KIND_NAME(sModels, "3DModels(NW4R)");
KIND_NAME(sPalettes, "Palettes(NW4R)");
KIND_NAME(sTextures, "Textures(NW4R)");
KIND_NAME(sAnmChr, "AnmChr(NW4R)");
KIND_NAME(sAnmVis, "AnmVis(NW4R)");
KIND_NAME(sAnmClr, "AnmClr(NW4R)");
KIND_NAME(sAnmTexPat, "AnmTexPat(NW4R)");
KIND_NAME(sAnmTexSrt, "AnmTexSrt(NW4R)");
KIND_NAME(sAnmShp, "AnmShp(NW4R)");
KIND_NAME(sAnmScn, "AnmScn(NW4R)");
#pragma force_active on
KIND_NAME(sExternal, "External");
#pragma force_active reset

} // namespace

ResMdl ResFile::GetResMdl(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sModels)];
    if (dictionary != NULL) {
        return ResMdl(ResDic(dictionary)[name]);
    }
    return ResMdl(NULL);
}

ResMdl ResFile::GetResMdl(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sModels)];
    if (dictionary != NULL) {
        return ResMdl(ResDic(dictionary)[index]);
    }
    return ResMdl(NULL);
}

ResMdl ResFile::GetResMdl(u32 index) const {
    return GetResMdl(static_cast<int>(index));
}

ResPltt ResFile::GetResPltt(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sPalettes)];
    if (dictionary != NULL) {
        return ResPltt(ResDic(dictionary)[name]);
    }
    return ResPltt(NULL);
}

ResPltt ResFile::GetResPltt(const char* name, u32 length) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sPalettes)];
    if (dictionary != NULL) {
        return ResPltt(ResDic(dictionary).Find(name, length));
    }
    return ResPltt(NULL);
}

ResPltt ResFile::GetResPltt(const ResName name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sPalettes)];
    if (dictionary != NULL) {
        return ResPltt(ResDic(dictionary)[name]);
    }
    return ResPltt(NULL);
}

ResPltt ResFile::GetResPltt(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sPalettes)];
    if (dictionary != NULL) {
        return ResPltt(ResDic(dictionary)[index]);
    }
    return ResPltt(NULL);
}

ResPltt ResFile::GetResPltt(u32 index) const {
    return GetResPltt(static_cast<int>(index));
}

ResTex ResFile::GetResTex(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sTextures)];
    if (dictionary != NULL) {
        return ResTex(ResDic(dictionary)[name]);
    }
    return ResTex(NULL);
}

ResTex ResFile::GetResTex(const char* name, u32 length) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sTextures)];
    if (dictionary != NULL) {
        return ResTex(ResDic(dictionary).Find(name, length));
    }
    return ResTex(NULL);
}

ResTex ResFile::GetResTex(const ResName name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sTextures)];
    if (dictionary != NULL) {
        return ResTex(ResDic(dictionary)[name]);
    }
    return ResTex(NULL);
}

ResTex ResFile::GetResTex(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sTextures)];
    if (dictionary != NULL) {
        return ResTex(ResDic(dictionary)[index]);
    }
    return ResTex(NULL);
}

ResTex ResFile::GetResTex(u32 index) const {
    return GetResTex(static_cast<int>(index));
}

ResAnmChr ResFile::GetResAnmChr(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmChr)];
    if (dictionary != NULL) {
        return ResAnmChr(ResDic(dictionary)[name]);
    }
    return ResAnmChr(NULL);
}

ResAnmChr ResFile::GetResAnmChr(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmChr)];
    if (dictionary != NULL) {
        return ResAnmChr(ResDic(dictionary)[index]);
    }
    return ResAnmChr(NULL);
}

ResAnmChr ResFile::GetResAnmChr(u32 index) const {
    return GetResAnmChr(static_cast<int>(index));
}

ResAnmVis ResFile::GetResAnmVis(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmVis)];
    if (dictionary != NULL) {
        return ResAnmVis(ResDic(dictionary)[name]);
    }
    return ResAnmVis(NULL);
}

ResAnmVis ResFile::GetResAnmVis(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmVis)];
    if (dictionary != NULL) {
        return ResAnmVis(ResDic(dictionary)[index]);
    }
    return ResAnmVis(NULL);
}

ResAnmVis ResFile::GetResAnmVis(u32 index) const {
    return GetResAnmVis(static_cast<int>(index));
}

ResAnmClr ResFile::GetResAnmClr(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmClr)];
    if (dictionary != NULL) {
        return ResAnmClr(ResDic(dictionary)[name]);
    }
    return ResAnmClr(NULL);
}

ResAnmClr ResFile::GetResAnmClr(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmClr)];
    if (dictionary != NULL) {
        return ResAnmClr(ResDic(dictionary)[index]);
    }
    return ResAnmClr(NULL);
}

ResAnmClr ResFile::GetResAnmClr(u32 index) const {
    return GetResAnmClr(static_cast<int>(index));
}

ResAnmTexPat ResFile::GetResAnmTexPat(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexPat)];
    if (dictionary != NULL) {
        return ResAnmTexPat(ResDic(dictionary)[name]);
    }
    return ResAnmTexPat(NULL);
}

ResAnmTexPat ResFile::GetResAnmTexPat(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexPat)];
    if (dictionary != NULL) {
        return ResAnmTexPat(ResDic(dictionary)[index]);
    }
    return ResAnmTexPat(NULL);
}

ResAnmTexPat ResFile::GetResAnmTexPat(u32 index) const {
    return GetResAnmTexPat(static_cast<int>(index));
}

ResAnmTexSrt ResFile::GetResAnmTexSrt(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexSrt)];
    if (dictionary != NULL) {
        return ResAnmTexSrt(ResDic(dictionary)[name]);
    }
    return ResAnmTexSrt(NULL);
}

ResAnmTexSrt ResFile::GetResAnmTexSrt(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexSrt)];
    if (dictionary != NULL) {
        return ResAnmTexSrt(ResDic(dictionary)[index]);
    }
    return ResAnmTexSrt(NULL);
}

ResAnmTexSrt ResFile::GetResAnmTexSrt(u32 index) const {
    return GetResAnmTexSrt(static_cast<int>(index));
}

ResAnmShp ResFile::GetResAnmShp(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmShp)];
    if (dictionary != NULL) {
        return ResAnmShp(ResDic(dictionary)[name]);
    }
    return ResAnmShp(NULL);
}

ResAnmShp ResFile::GetResAnmShp(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmShp)];
    if (dictionary != NULL) {
        return ResAnmShp(ResDic(dictionary)[index]);
    }
    return ResAnmShp(NULL);
}

ResAnmShp ResFile::GetResAnmShp(u32 index) const {
    return GetResAnmShp(static_cast<int>(index));
}

ResAnmScn ResFile::GetResAnmScn(const char* name) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmScn)];
    if (dictionary != NULL) {
        return ResAnmScn(ResDic(dictionary)[name]);
    }
    return ResAnmScn(NULL);
}

ResAnmScn ResFile::GetResAnmScn(int index) const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmScn)];
    if (dictionary != NULL) {
        return ResAnmScn(ResDic(dictionary)[index]);
    }
    return ResAnmScn(NULL);
}

ResAnmScn ResFile::GetResAnmScn(u32 index) const {
    return GetResAnmScn(static_cast<int>(index));
}

u32 ResFile::GetResMdlNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sModels)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResPlttNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sPalettes)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResTexNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sTextures)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResAnmChrNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmChr)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResAnmVisNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmVis)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResAnmClrNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmClr)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResAnmTexPatNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexPat)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResAnmTexSrtNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexSrt)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResAnmShpNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmShp)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

u32 ResFile::GetResAnmScnNumEntries() const {
    void* dictionary = ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmScn)];
    if (dictionary != NULL) {
        return ResDic(dictionary).GetNumData();
    }
    return 0;
}

bool ResFile::HasResMdl() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sModels)] != NULL;
}

bool ResFile::HasResAnmChr() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmChr)] != NULL;
}

bool ResFile::HasResAnmVis() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmVis)] != NULL;
}

bool ResFile::HasResAnmClr() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmClr)] != NULL;
}

bool ResFile::HasResAnmTexPat() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexPat)] != NULL;
}

bool ResFile::HasResAnmTexSrt() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmTexSrt)] != NULL;
}

bool ResFile::HasResAnmShp() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmShp)] != NULL;
}

bool ResFile::HasResAnmScn() const {
    return ResDic(const_cast<ResDicData*>(&ref().kinds))[ResName(&sAnmScn)] != NULL;
}

bool ResFile::Bind(const ResFile file) {
    u32 i;
    bool isBound = true;
    u32 modelCount = GetResMdlNumEntries();
    for (i = 0; i < modelCount; i++) {
        isBound = GetResMdl(i).Bind(file) && isBound;
    }
    u32 patternCount = GetResAnmTexPatNumEntries();
    for (i = 0; i < patternCount; i++) {
        isBound = GetResAnmTexPat(i).Bind(file);
    }
    return isBound;
}

void ResFile::Release() {
    u32 i;
    u32 modelCount = GetResMdlNumEntries();
    for (i = 0; i < modelCount; i++) {
        GetResMdl(i).Release();
    }
    u32 patternCount = GetResAnmTexPatNumEntries();
    for (i = 0; i < patternCount; i++) {
        GetResAnmTexPat(i).Release();
    }
}

void ResFile::Init() {
    u32 i;
    u32 modelCount = GetResMdlNumEntries();
    for (i = 0; i < modelCount; i++) {
        GetResMdl(i).Init();
    }
    u32 textureCount = GetResTexNumEntries();
    for (i = 0; i < textureCount; i++) {
        GetResTex(i).Init();
    }
    u32 paletteCount = GetResPlttNumEntries();
    for (i = 0; i < paletteCount; i++) {
        GetResPltt(i).Init();
    }
}

void ResFile::Terminate() {
    u32 i;
    u32 modelCount = GetResMdlNumEntries();
    for (i = 0; i < modelCount; i++) {
        GetResMdl(i).Terminate();
    }
}

bool ResFile::CheckRevision() const {
    u32 i;
    u32 modelCount = GetResMdlNumEntries();
    for (i = 0; i < modelCount; i++) {
        if (!GetResMdl(i).CheckRevision()) {
            return false;
        }
    }
    u32 textureCount = GetResTexNumEntries();
    for (i = 0; i < textureCount; i++) {
        if (!GetResTex(i).CheckRevision()) {
            return false;
        }
    }
    u32 paletteCount = GetResPlttNumEntries();
    for (i = 0; i < paletteCount; i++) {
        if (!GetResPltt(i).CheckRevision()) {
            return false;
        }
    }
    u32 anmChrCount = GetResAnmChrNumEntries();
    for (i = 0; i < anmChrCount; i++) {
        if (!GetResAnmChr(i).CheckRevision()) {
            return false;
        }
    }
    u32 anmVisCount = GetResAnmVisNumEntries();
    for (i = 0; i < anmVisCount; i++) {
        if (!GetResAnmVis(i).CheckRevision()) {
            return false;
        }
    }
    u32 anmClrCount = GetResAnmClrNumEntries();
    for (i = 0; i < anmClrCount; i++) {
        if (!GetResAnmClr(i).CheckRevision()) {
            return false;
        }
    }
    u32 patternCount = GetResAnmTexPatNumEntries();
    for (i = 0; i < patternCount; i++) {
        if (!GetResAnmTexPat(i).CheckRevision()) {
            return false;
        }
    }
    u32 anmTexSrtCount = GetResAnmTexSrtNumEntries();
    for (i = 0; i < anmTexSrtCount; i++) {
        if (!GetResAnmTexSrt(i).CheckRevision()) {
            return false;
        }
    }
    u32 anmShpCount = GetResAnmShpNumEntries();
    for (i = 0; i < anmShpCount; i++) {
        if (!GetResAnmShp(i).CheckRevision()) {
            return false;
        }
    }
    u32 anmScnCount = GetResAnmScnNumEntries();
    for (i = 0; i < anmScnCount; i++) {
        if (!GetResAnmScn(i).CheckRevision()) {
            return false;
        }
    }
    return true;
}

} // namespace g3d
} // namespace nw4r
