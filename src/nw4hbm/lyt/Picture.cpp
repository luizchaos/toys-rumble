#include "nw4hbm/lyt.h"

namespace nw4hbm {
namespace lyt {

ut::detail::RuntimeTypeInfo Picture::typeInfo(&Pane::typeInfo);

Picture::Picture(const res::Picture* file, const ResBlockSet& blocks) : Pane(file) {
    u8 textureCount = ut::Min<u8>(file->texCoordCount, 8);
    Init(textureCount);
    for (int i = 0; i < detail::CORNER_COUNT; i++) {
        vertexColors_[i] = file->vertexColors[i];
    }
    if (textureCount != 0 && !texCoords_.IsEmpty()) {
        texCoords_.Copy(&file[1], textureCount);
    }

    void* memory = Layout::AllocMemory(sizeof(Material));
    if (memory != NULL) {
        const u32* materials = detail::AtOffset<u32>(blocks.materials, sizeof(res::MaterialList));
        const res::Material* material = detail::AtOffset<res::Material>(blocks.materials, materials[file->material]);
        material_ = new (memory) Material(material, blocks);
    }
}

void Picture::Init(u8 textureCount) {
    if (textureCount != 0) {
        ReserveTexCoord(textureCount);
    }
}

Picture::~Picture() {
    if (material_ != NULL && !material_->IsUserAllocated()) {
        material_->~Material();
        Layout::FreeMemory(material_);
        material_ = NULL;
    }
    texCoords_.Free();
}

void Picture::Append(TPLPalette* file) {
    GXTexObj texture;
    detail::InitGXTexObjFromTPL(&texture, file, 0);
    Append(texture);
}

void Picture::Append(const GXTexObj& texture) {
    if (material_->GetTextureNum() >= material_->GetTextureCap() ||
        material_->GetTextureNum() >= material_->GetTexCoordGenCap()) {
        return;
    }
    u8 index = material_->GetTextureNum();
    material_->SetTextureNum(index + 1);
    material_->SetTexture(index, texture);
    material_->SetTexCoordGenNum(material_->GetTextureNum());
    material_->SetTexCoordGen(index, TexCoordGen());
    SetTexCoordNum(material_->GetTextureNum());
    if (size_ == Size(0.0f, 0.0f) && material_->GetTextureNum() == 1) {
        size_ = detail::GetTextureSize(material_, 0);
    }
}

void Picture::ReserveTexCoord(u8 count) {
    texCoords_.Reserve(count);
}

void Picture::SetTexCoordNum(u8 count) {
    texCoords_.SetSize(count);
}

ut::Color Picture::GetVtxColor(u32 index) const {
    return vertexColors_[index];
}

void Picture::SetVtxColor(u32 index, ut::Color color) {
    vertexColors_[index] = color;
}

u8 Picture::GetVtxColorElement(u32 index) const {
    return detail::GetVtxColorElement(vertexColors_, index);
}

void Picture::SetVtxColorElement(u32 index, u8 value) {
    detail::SetVtxColorElement(vertexColors_, index, value);
}

void Picture::DrawSelf(const DrawInfo& info) {
    if (material_ == NULL) {
        return;
    }
    LoadMtx(info);
    bool hasColors = material_->SetupGX(detail::IsModulateVertexColor(vertexColors_, globalAlpha_), globalAlpha_);
    detail::SetVertexFormat(hasColors, texCoords_.GetSize());
    detail::DrawQuad(GetVtxPos(), size_, texCoords_.GetSize(), texCoords_.GetArray(),
                     hasColors ? vertexColors_ : NULL, globalAlpha_);
}

} // namespace lyt
} // namespace nw4hbm
