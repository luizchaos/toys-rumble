#include "game/ui/BUILayout.h"

BUILayout::BUILayout() {}

BUILayout::~BUILayout() {}

void BUILayout::Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background) {
    layout_.Load(path, name, fonts, background);
}

void BUILayout::Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts,
                     int background) {
    layout_.Load(paths, name, fonts, background);
}

bool BUILayout::AttachChild(const char* paneName, std::tr1::shared_ptr<BUILayout> child) {
    if (!AddChild(child)) {
        return false;
    }
    return layout_.AttachLayout(paneName, &child->layout_);
}

void BUILayout::Calc() {
    layout_.Calc();
    BUI::Calc();
}

void BUILayout::Draw() {
    if (IsVisible()) {
        layout_.Draw();
        BUI::Draw();
    }
}
