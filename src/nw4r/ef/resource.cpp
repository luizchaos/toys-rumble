#include <stddef.h>
#include <string.h>

#include "nw4r/ef.h"

namespace nw4r {
namespace ef {

Resource Resource::mResource;

Resource* Resource::GetInstance() {
    return &mResource;
}

Resource::Resource() {
    Initialize();
}

void Resource::Initialize() {
    ut::List_Init(&effectProjects_, offsetof(EffectProject, link));
    ut::List_Init(&textureProjects_, offsetof(TextureProject, link));
    emitterCount_ = 0;
    textureCount_ = 0;
}

struct FileHeader {
    char magic[4];
    u8 byteOrder[2];
    u16 version;
    u32 fileSize;
    u16 headerSize;
    u16 blockCount;
};

struct BlockHeader {
    char magic[4];
    u32 size;
};

// After this, for each entry: the length of the name, the name, the offset and the size. They are not aligned.
struct NameTable {
    u32 size;
    u16 count;
    u16 unk6;
};

void breffRelocate(EffectProject* project) {
    u8* table = reinterpret_cast<u8*>(project);
    table += project->headerSize;
    u8* data = table;
    NameTable* names = reinterpret_cast<NameTable*>(table);
    data += sizeof(NameTable);
    for (int i = 0; i < names->count; i++) {
        int length = (data[0] << 8) + data[1];
        data += sizeof(u16);
        char* name = reinterpret_cast<char*>(data);
        data += length;
        u32 offset = (data[0] << 24) + (data[1] << 16) + (data[2] << 8) + data[3];
        data += sizeof(u32);
        u32 size = (data[0] << 24) + (data[1] << 16) + (data[2] << 8) + data[3];
        data += sizeof(u32);
        EmitterResource* resource = reinterpret_cast<EmitterResource*>(reinterpret_cast<u8*>(names) + offset);
        resource->name = name;
        resource->LocateTracks();
    }
}

static u16 breffNumEmitter(EffectProject* project) {
    u8* table = reinterpret_cast<u8*>(project);
    table += project->headerSize;
    NameTable* names = reinterpret_cast<NameTable*>(table);
    return names->count;
}

static u16 breftNumTexture(TextureProject* project) {
    u8* table = reinterpret_cast<u8*>(project);
    table += project->headerSize;
    NameTable* names = reinterpret_cast<NameTable*>(table);
    return names->count;
}

static EmitterResource* breffSearchName(EffectProject* project, const char* wanted) {
    u8* table = reinterpret_cast<u8*>(project);
    table += project->headerSize;
    u8* data = table;
    NameTable* names = reinterpret_cast<NameTable*>(table);
    data += sizeof(NameTable);
    for (int i = 0; i < names->count; i++) {
        int length = (data[0] << 8) + data[1];
        data += sizeof(u16);
        char* name = reinterpret_cast<char*>(data);
        data += length;
        u32 offset = (data[0] << 24) + (data[1] << 16) + (data[2] << 8) + data[3];
        data += sizeof(u32);
        data += sizeof(u32);
        if (strcmp(wanted, name) == 0) {
            return reinterpret_cast<EmitterResource*>(reinterpret_cast<u8*>(names) + offset);
        }
    }
    return NULL;
}

static EmitterResource* breffIndexOf(EffectProject* project, u16 index) {
    u8* table = reinterpret_cast<u8*>(project);
    table += project->headerSize;
    u8* data = table;
    NameTable* names = reinterpret_cast<NameTable*>(table);
    if (index >= names->count) {
        return NULL;
    }

    data += sizeof(NameTable);
    for (int i = 0; i < names->count; i++) {
        int length = (data[0] << 8) + data[1];
        data += sizeof(u16);
        char* name = reinterpret_cast<char*>(data);
        data += length;
        u32 offset = (data[0] << 24) + (data[1] << 16) + (data[2] << 8) + data[3];
        data += sizeof(u32);
        data += sizeof(u32);
        if (i == index) {
            return reinterpret_cast<EmitterResource*>(reinterpret_cast<u8*>(names) + offset);
        }
    }
    return NULL;
}

static void breftRelocate(TextureProject* project) {
    u8* table = reinterpret_cast<u8*>(project);
    table += project->headerSize;
    u8* data = table;
    NameTable* names = reinterpret_cast<NameTable*>(table);
    data += sizeof(NameTable);
    for (int i = 0; i < names->count; i++) {
        int length = (data[0] << 8) + data[1];
        data += sizeof(u16);
        char* name = reinterpret_cast<char*>(data);
        data += length;
        u32 offset = (data[0] << 24) + (data[1] << 16) + (data[2] << 8) + data[3];
        data += sizeof(u32);
        u32 size = (data[0] << 24) + (data[1] << 16) + (data[2] << 8) + data[3];
        data += sizeof(u32);
        TextureData* texture = reinterpret_cast<TextureData*>(reinterpret_cast<u8*>(names) + offset);
        texture->name = name;
        texture->image = reinterpret_cast<u8*>(texture) + sizeof(TextureData);
        texture->palette = reinterpret_cast<u8*>(texture) + sizeof(TextureData) + texture->imageSize;
    }
}

static TextureData* breftSearchName(TextureProject* project, const char* wanted) {
    u8* table = reinterpret_cast<u8*>(project);
    table += project->headerSize;
    u8* data = table;
    NameTable* names = reinterpret_cast<NameTable*>(table);
    data += sizeof(NameTable);
    for (int i = 0; i < names->count; i++) {
        int length = (data[0] << 8) + data[1];
        data += sizeof(u16);
        char* name = reinterpret_cast<char*>(data);
        data += length;
        u32 offset = (data[0] << 24) + (data[1] << 16) + (data[2] << 8) + data[3];
        data += sizeof(u32);
        data += sizeof(u32);
        if (strcmp(wanted, name) == 0) {
            return reinterpret_cast<TextureData*>(reinterpret_cast<u8*>(names) + offset);
        }
    }
    return NULL;
}

EffectProject* Resource::Add(u8* file) {
    u8* data = file;
    FileHeader* fileHeader = reinterpret_cast<FileHeader*>(data);
    data += fileHeader->headerSize;
    BlockHeader* blockHeader = reinterpret_cast<BlockHeader*>(data);
    data += sizeof(BlockHeader);

    EffectProject* project = reinterpret_cast<EffectProject*>(data);
    memset(&project->link, 0, sizeof(ut::Link));
    ut::List_Append(&effectProjects_, project);
    emitterCount_ += breffNumEmitter(project);
    breffRelocate(project);
    return project;
}

ResEmitter Resource::FindEmitter(const char* name, EffectProject* project) const {
    EmitterResource* const resource = _FindEmitter(name, project);
    return ResEmitter(resource);
}

// Looks first in `project`, and then from the last file to the first
EmitterResource* Resource::_FindEmitter(const char* name, EffectProject* project) const {
    EmitterResource* result;
    if (project != NULL) {
        result = breffSearchName(project, name);
        if (result != NULL) {
            return result;
        }
    }

    project = static_cast<EffectProject*>(ut::List_GetLast(&effectProjects_));
    while (project != NULL) {
        result = breffSearchName(project, name);
        if (result != NULL) {
            return result;
        }
        project = static_cast<EffectProject*>(ut::List_GetPrev(&effectProjects_, project));
    }
    return NULL;
}

ResTexture Resource::FindTexture(const char* name, TextureProject* project) const {
    TextureData* texture = _FindTexture(name, project);
    return ResTexture(texture);
}

TextureData* Resource::_FindTexture(const char* name, TextureProject* project) const {
    TextureData* result;
    if (name[0] == 0) {
        return NULL;
    }

    if (project != NULL) {
        result = breftSearchName(project, name);
        if (result != NULL) {
            return result;
        }
    }

    project = static_cast<TextureProject*>(ut::List_GetLast(&textureProjects_));
    while (project != NULL) {
        result = breftSearchName(project, name);
        if (result != NULL) {
            return result;
        }
        project = static_cast<TextureProject*>(ut::List_GetPrev(&textureProjects_, project));
    }
    return NULL;
}

u32 Resource::NumEmitter(EffectProject* project) const {
    if (project != NULL) {
        return breffNumEmitter(project);
    }
    return emitterCount_;
}

EmitterResource* Resource::_GetEmitterIndexOf(u32 index, EffectProject* project) const {
    if (project != NULL) {
        u16 count = breffNumEmitter(project);
        if (index < count) {
            return breffIndexOf(project, index);
        }
        return NULL;
    }

    project = static_cast<EffectProject*>(ut::List_GetFirst(&effectProjects_));
    while (project != NULL) {
        u16 count = breffNumEmitter(project);
        if (index < count) {
            return breffIndexOf(project, index);
        }
        index -= count;
        project = static_cast<EffectProject*>(ut::List_GetNext(&effectProjects_, project));
    }
    return NULL;
}

TextureProject* Resource::AddTexture(u8* file) {
    u8* data = file;
    FileHeader* fileHeader = reinterpret_cast<FileHeader*>(data);
    data += fileHeader->headerSize;
    BlockHeader* blockHeader = reinterpret_cast<BlockHeader*>(data);
    data += sizeof(BlockHeader);

    TextureProject* project = reinterpret_cast<TextureProject*>(data);
    memset(&project->link, 0, sizeof(ut::Link));
    ut::List_Append(&textureProjects_, project);
    textureCount_ += breftNumTexture(project);
    breftRelocate(project);
    return project;
}

u32 Resource::relocateCurveTexture(u8* curve, const EmitterResource* emitter) {
#pragma unused(emitter)
    u32 errors = 0;

    CurveHeader* header = reinterpret_cast<CurveHeader*>(curve);
    CurveTable* keys = reinterpret_cast<CurveTable*>(reinterpret_cast<u8*>(header) + sizeof(CurveHeader));
    CurveTable* ranges = reinterpret_cast<CurveTable*>(reinterpret_cast<u8*>(keys) + header->keyTableSize);
    CurveTable* randoms = reinterpret_cast<CurveTable*>(reinterpret_cast<u8*>(ranges) + header->rangeTableSize);
    CurveNameTable* names =
        reinterpret_cast<CurveNameTable*>(reinterpret_cast<u8*>(randoms) + header->randomTableSize);
    if (header->nameTableSize == 0) {
        return 0;
    }

    u8* name = reinterpret_cast<u8*>(names) + offsetof(CurveNameTable, pointers) + names->count * sizeof(u32);
    for (int i = 0; i < names->count; i++) {
        int length = *reinterpret_cast<u16*>(name);
        name += sizeof(u16);
        names->pointers[i] = reinterpret_cast<u32>(_FindTexture(reinterpret_cast<const char*>(name), NULL));
        if (name[0] != 0 && names->pointers[i] == 0) {
            errors++;
        }
        name += length;
    }
    return errors;
}

u32 Resource::relocateCurveChild(u8* curve, const EmitterResource* emitter) {
#pragma unused(emitter)
    u32 errors = 0;

    CurveHeader* header = reinterpret_cast<CurveHeader*>(curve);
    CurveTable* keys = reinterpret_cast<CurveTable*>(reinterpret_cast<u8*>(header) + sizeof(CurveHeader));
    CurveTable* ranges = reinterpret_cast<CurveTable*>(reinterpret_cast<u8*>(keys) + header->keyTableSize);
    CurveTable* randoms = reinterpret_cast<CurveTable*>(reinterpret_cast<u8*>(ranges) + header->rangeTableSize);
    CurveNameTable* names =
        reinterpret_cast<CurveNameTable*>(reinterpret_cast<u8*>(randoms) + header->randomTableSize);
    if (header->nameTableSize == 0) {
        return 0;
    }

    u8* name = reinterpret_cast<u8*>(names) + offsetof(CurveNameTable, pointers) + names->count * sizeof(u32);
    for (int i = 0; i < names->count; i++) {
        int length = *reinterpret_cast<u16*>(name);
        name += sizeof(u16);
        names->pointers[i] = reinterpret_cast<u32>(_FindEmitter(reinterpret_cast<char*>(name), NULL));
        if (names->pointers[i] == 0) {
            errors++;
        }
        name += length;
    }
    return errors;
}

u32 Resource::RelocateCommand() {
    u32 errors = 0;
    for (u32 index = 0; index < NumEmitter(NULL); index++) {
        u8 emitterErrors = 0;
        EmitterResource* resource = _GetEmitterIndexOf(index, NULL);
        if (resource == NULL) {
            continue;
        }

        ParticleParameterDesc* desc = resource->GetParticleParameterDesc();
        TextureData** textures = desc->textures;
        u8* name = desc->textureNames;
        for (int i = 0; i < TEXTURE_LAYER_COUNT; i++) {
            u16 length = *reinterpret_cast<u16*>(name);
            name += sizeof(u16);
            textures[i] = _FindTexture(reinterpret_cast<char*>(name), NULL);
            if (name[0] != 0 && textures[i] == NULL) {
                emitterErrors++;
            }
            name += length;
        }

        for (u16 track = 0; track < resource->GetParticleTrackCount(); track++) {
            u8* curve = resource->GetParticleTrack(track);
            CurveHeader* header = reinterpret_cast<CurveHeader*>(curve);
            if (!(header->magic >= CURVE_MAGIC_BAKED && header->magic <= CURVE_MAGIC)) {
                continue;
            }

            switch (header->type) {
            case CURVE_TYPE_TEXTURE: {
                u8 count = relocateCurveTexture(curve, resource);
                emitterErrors += count;
                break;
            }
            case CURVE_TYPE_CHILD:
            case CURVE_TYPE_POST_FIELD: {
                u8 count = relocateCurveChild(curve, resource);
                emitterErrors += count;
                break;
            }
            }
        }

        // An effect with errors can't be created
        if (emitterErrors != 0) {
            resource->GetEmitterDesc()->commonFlags &= ~EmitterDesc::RELOCATED;
        } else {
            resource->GetEmitterDesc()->commonFlags |= EmitterDesc::RELOCATED;
        }
        errors += emitterErrors;
    }
    return errors;
}

bool Resource::RemoveEffectProject(EffectProject* project) {
    EffectProject* other = static_cast<EffectProject*>(ut::List_GetFirst(&effectProjects_));
    for (; other != NULL; other = static_cast<EffectProject*>(ut::List_GetNext(&effectProjects_, other))) {
        if (other != project) {
            continue;
        }
        ut::List_Remove(&effectProjects_, project);
        emitterCount_ -= project != NULL ? breffNumEmitter(project) : emitterCount_;
        return true;
    }
    return false;
}

bool Resource::RemoveTextureProject(TextureProject* project) {
    TextureProject* other = static_cast<TextureProject*>(ut::List_GetFirst(&textureProjects_));
    for (; other != NULL; other = static_cast<TextureProject*>(ut::List_GetNext(&textureProjects_, other))) {
        if (other != project) {
            continue;
        }
        ut::List_Remove(&textureProjects_, project);
        textureCount_ -= project != NULL ? breftNumTexture(project) : textureCount_;
        return true;
    }
    return false;
}

} // namespace ef
} // namespace nw4r
