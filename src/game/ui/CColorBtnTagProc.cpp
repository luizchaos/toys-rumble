#include "game/ui/CColorBtnTagProc.h"

#include "nw4r/lyt.h"

namespace {

enum Tags {
    CHARACTER_TAG = 1, // The next character is one of the two below
    TAG_END = 1,
    TAG_BEGIN = 2,
};

} // namespace

CColorBtnTagProc CColorBtnTagProc::sInstance;
nw4r::ut::Color CColorBtnTagProc::sTopColors[BUTTON_COUNT];
nw4r::ut::Color CColorBtnTagProc::sBottomColors[BUTTON_COUNT];

void CColorBtnTagProc::Attach(nw4r::lyt::Pane* pane) {
    if (pane != NULL) {
        nw4r::lyt::TextBox* textBox = nw4r::ut::DynamicCast<nw4r::lyt::TextBox*>(pane);
        if (textBox != NULL) {
            textBox->SetTagProcessor(&sInstance);
        }
    }
}

CColorBtnTagProc::~CColorBtnTagProc() {}

CColorBtnTagProc::Operation CColorBtnTagProc::Process(u16 character, Context* context) {
    nw4r::ut::TextWriterBase<wchar_t>* writer = context->writer;
    if (character == CHARACTER_TAG) {
        int tag = *context->text++;
        switch (tag) {
        case TAG_BEGIN: {
            u16 picture = *context->text;
            gradationMode_ = writer->GetGradationMode();
            topColor_ = writer->GetTextColorStart();
            bottomColor_ = writer->GetTextColorEnd();
            writer->SetGradationMode(nw4r::ut::CharWriter::GRADATION_VERTICAL);

            switch (picture) {
            case 0xE103:
                writer->SetTextColor(sTopColors[BUTTON_A], sBottomColors[BUTTON_A]);
                break;
            case 0xE104:
                writer->SetTextColor(sTopColors[BUTTON_B], sBottomColors[BUTTON_B]);
                break;
            case 0xE109:
                writer->SetTextColor(sTopColors[BUTTON_C], sBottomColors[BUTTON_C]);
                break;
            case 0xE10C:
                writer->SetTextColor(sTopColors[BUTTON_Z], sBottomColors[BUTTON_Z]);
                break;
            case 0xE102:
            case 0xE105:
            case 0xE106:
            case 0xE107:
            case 0xE108:
            case 0xE10A:
            case 0xE10B:
                writer->SetTextColor(sTopColors[BUTTON_OTHER], sBottomColors[BUTTON_OTHER]);
                break;
            }
            return OPERATION_DEFAULT;
        }
        case TAG_END:
            writer->SetTextColor(topColor_, bottomColor_);
            writer->SetGradationMode(gradationMode_);
            return OPERATION_DEFAULT;
        }
    }
    return TagProcessorBase<wchar_t>::Process(character, context);
}

CColorBtnTagProc::Operation CColorBtnTagProc::CalcRect(nw4r::ut::Rect* rect, u16 character, Context* context) {
    if (character == CHARACTER_TAG) {
        int tag = *context->text++;
        if (tag == TAG_END || tag == TAG_BEGIN) {
            return OPERATION_DEFAULT;
        }
    }
    return TagProcessorBase<wchar_t>::CalcRect(rect, character, context);
}

void CColorBtnTagProc::SetColor(int button, nw4r::ut::Color top, nw4r::ut::Color bottom) {
    sTopColors[button] = top;
    sBottomColors[button] = bottom;
}
