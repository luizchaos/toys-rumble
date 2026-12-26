#include "game/ui/IColorConst.h"

#include <string>

#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/ui/CColorBtnTagProc.h"
#include "game/ui/CLayout.h"
#include "nw4r/lyt.h"

namespace {

class CColorConst : public IColorConst {
public:
    virtual nw4r::ut::Color GetTextColor(int index, int end) const;
    virtual nw4r::ut::Color GetVertexColor(int index, int end) const;
    virtual bool SetTextColor(nw4r::lyt::Pane* pane, int index, int mode) const;
    virtual bool SetTextColor(CLayout* layout, const char* paneName, int index, int mode) const;
    virtual bool SetVertexColor(nw4r::lyt::Pane* pane, int index, int mode) const;
    virtual bool SetVertexColor(CLayout* layout, const char* paneName, int index, int mode) const;

    void Read(CLayout& layout);

private:
    nw4r::ut::Color colors_[COLOR_COUNT][4];
};

std::tr1::shared_ptr<CColorConst> spInstance;

} // namespace

inline void CColorConst::Read(CLayout& layout) {
    static const char* sTextPanes[COLOR_COUNT] = {
        "PIINAME_NORMAL", "PIINAME_DEAD", "PIINAME_PREFIXED", "PIINAME_RARE", "PIINAME_MINE", "PIINAME_OTHER_P",
        "GC_BUTTON_A",    "GC_BUTTON_B",  "GC_STICK_SUB",     "GC_TRIGGER_Z", "GC_OTHER",
    };
    static const char* sPicturePanes[COLOR_COUNT] = {
        NULL,          NULL,          NULL,          NULL,        NULL,         NULL,         NULL,         NULL,
        NULL,          NULL,          NULL,          "TYPE_NORMAL", "TYPE_BATTLE", "TYPE_HIKOU", "TYPE_POISON",
        "TYPE_JIMEN",  "TYPE_IWA",    "TYPE_MUSHI",  "TYPE_GHOST", "TYPE_METAL", NULL,        "TYPE_FIRE",
        "TYPE_WATER",  "TYPE_KUSA",   "TYPE_ELECTRIC", "TYPE_SP", "TYPE_KOORI", "TYPE_DRAGON", "TYPE_AKU",
    };

    for (int i = 0; i < COLOR_COUNT; i++) {
        if (sTextPanes[i] != NULL) {
            nw4r::lyt::Pane* pane = layout.FindPane(sTextPanes[i]);
            nw4r::lyt::TextBox* textBox = nw4r::ut::DynamicCast<nw4r::lyt::TextBox*>(pane);
            colors_[i][0] = colors_[i][1] = textBox->GetTextColor(0);
            colors_[i][2] = colors_[i][3] = textBox->GetTextColor(1);
        }
    }
    for (int i = 0; i < COLOR_COUNT; i++) {
        if (sPicturePanes[i] != NULL) {
            nw4r::lyt::Pane* pane = layout.FindPane(sPicturePanes[i]);
            nw4r::lyt::Picture* picture = nw4r::ut::DynamicCast<nw4r::lyt::Picture*>(pane);
            colors_[i][0] = picture->GetVtxColor(0);
            colors_[i][1] = picture->GetVtxColor(1);
            colors_[i][2] = picture->GetVtxColor(2);
            colors_[i][3] = picture->GetVtxColor(3);
        }
    }
}

void CreateColorConst(bool background) {
    spInstance.reset(new CColorConst);
    CColorConst* instance = spInstance.get();
    {
        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        CLayout layout;
        layout.Load(gCommonLayoutPaths, "colorconst", fonts, background);
        instance->Read(layout);
    }
    for (int i = 0; i < CColorBtnTagProc::BUTTON_COUNT; i++) {
        int color = i + COLOR_BUTTONS;
        CColorBtnTagProc::SetColor(i, spInstance->GetTextColor(color, 0), spInstance->GetTextColor(color, 1));
    }
}

nw4r::ut::Color CColorConst::GetTextColor(int index, int end) const {
    return colors_[index][end * 2];
}

IColorConst* GetColorConst() {
    return spInstance.get();
}

void FreeColorConst() {
    spInstance.reset();
}

bool CColorConst::SetVertexColor(nw4r::lyt::Pane* pane, int index, int mode) const {
    if (pane == NULL) {
        return false;
    }
    nw4r::lyt::Picture* picture = nw4r::ut::DynamicCast<nw4r::lyt::Picture*>(pane);
    if (picture != NULL) {
        if (mode == 4) { // All of them
            picture->SetVtxColor(0, GetVertexColor(index, 0));
            picture->SetVtxColor(1, GetVertexColor(index, 1));
            picture->SetVtxColor(2, GetVertexColor(index, 2));
            picture->SetVtxColor(3, GetVertexColor(index, 3));
        } else {
            picture->SetVtxColor(mode, GetVertexColor(index, mode));
        }
        return true;
    }
    return false;
}

nw4r::ut::Color CColorConst::GetVertexColor(int index, int end) const {
    return colors_[index][end];
}

bool CColorConst::SetVertexColor(CLayout* layout, const char* paneName, int index, int mode) const {
    return SetVertexColor(layout->FindPane(paneName), index, mode);
}

bool CColorConst::SetTextColor(nw4r::lyt::Pane* pane, int index, int mode) const {
    if (pane == NULL) {
        return false;
    }
    nw4r::lyt::TextBox* textBox = nw4r::ut::DynamicCast<nw4r::lyt::TextBox*>(pane);
    if (textBox != NULL) {
        if (mode == 2) { // Both of them
            textBox->SetTextColor(0, GetTextColor(index, 0));
            textBox->SetTextColor(1, GetTextColor(index, 1));
        } else {
            textBox->SetTextColor(mode, GetTextColor(index, mode));
        }
        return true;
    }
    return false;
}

inline bool CColorConst::SetTextColor(CLayout* layout, const char* paneName, int index, int mode) const {
    // Some texts have a pane only for the color
    bool isFound = SetTextColor(layout->FindPane((std::string(paneName) + "_c").c_str()), index, mode);
    if (isFound) {
        return true;
    }
    return SetTextColor(layout->FindPane(paneName), index, mode);
}
