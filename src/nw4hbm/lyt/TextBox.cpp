#include "nw4hbm/lyt.h"

#include "revolution/gx.h"
#include "revolution/mtx.h"
#include <string.h>
#include <wchar.h>

namespace nw4hbm {
namespace lyt {

namespace {

u8 ClampColor(s16 value) {
    return value < 0 ? 0 : (value > 0xFF ? 0xFF : value);
}

ut::Color GetColor(const GXColorS10& source) {
    GXColor color;
    color.r = ClampColor(source.r);
    color.g = ClampColor(source.g);
    color.b = ClampColor(source.b);
    color.a = ClampColor(source.a);
    return color;
}

template <typename C>
int CalcLineRectImpl(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth,
                     bool* isOver) {
    ut::PrintContext<C> context = {writer, text, 0.0f, 0.0f, 0};
    const ut::Font* font = writer->GetFont();
    float x = 0.0f;
    bool hasCharSpace = false;
    ut::CharStrmReader reader = font->GetCharStrmReader();
    const C* lastPosition = (const C*)reader.GetCurrentPos();
    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = ut::Min(0.0f, writer->GetLineHeight());
    rect->bottom = ut::Max(0.0f, writer->GetLineHeight());
    *isOver = false;
    reader.Set(text);

    ut::Rect lastRect = *rect;
    for (u16 character = reader.Next(); (const C*)reader.GetCurrentPos() - text <= length;
         lastPosition = (const C*)reader.GetCurrentPos(), character = reader.Next(), lastRect = *rect) {
        if (static_cast<int>(character) < ' ') {
            ut::Rect tagRect(x, 0.0f, 0.0f, 0.0f);
            context.text = (const C*)reader.GetCurrentPos();
            context.flags = 0;
            context.flags |= hasCharSpace ? 0 : 1;
            writer->SetCursorX(x);
            typename ut::TagProcessorBase<C>::Operation operation =
                writer->GetTagProcessor().CalcRect(&tagRect, character, &context);
            reader.Set(context.text);
            rect->left = ut::Min(rect->left, tagRect.left);
            rect->top = ut::Min(rect->top, tagRect.top);
            rect->right = ut::Max(rect->right, tagRect.right);
            rect->bottom = ut::Max(rect->bottom, tagRect.bottom);
            x = writer->GetCursorX();
            if (rect->GetWidth() > maxWidth) {
                *isOver = true;
                break;
            }
            if (operation == ut::TagProcessorBase<C>::OPERATION_END) {
                return length;
            } else if (operation == ut::TagProcessorBase<C>::OPERATION_NO_CHAR_SPACE) {
                hasCharSpace = false;
            } else if (operation == ut::TagProcessorBase<C>::OPERATION_CHAR_SPACE) {
                hasCharSpace = true;
            } else if (operation == ut::TagProcessorBase<C>::OPERATION_NEXT_LINE) {
                break;
            }
        } else {
            if (hasCharSpace) {
                x += writer->GetCharSpace();
            }
            hasCharSpace = true;
            if (writer->IsWidthFixed()) {
                x += writer->GetFixedWidth();
            } else {
                x += writer->GetFont()->GetCharWidth(character) * writer->GetScaleX();
            }
            rect->left = ut::Min(rect->left, x);
            rect->right = ut::Max(rect->right, x);
            if (rect->GetWidth() > maxWidth) {
                *isOver = true;
                break;
            }
        }
    }

    if (*isOver && lastPosition != NULL) {
        *rect = lastRect;
        return lastPosition - text;
    }
    return (const C*)reader.GetCurrentPos() - text;
}

// The characters that fit in a line
template <typename C>
int CalcLineStrNum(float* width, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth,
                   bool* isOver) {
    ut::Rect rect;
    ut::TextWriterBase<C> copy = *writer;
    copy.SetCursor(0.0f, 0.0f);
    int count = CalcLineRectImpl(&rect, &copy, text, length, maxWidth, isOver);
    *width = rect.GetWidth();
    return count;
}

template <typename C>
void CalcStringRectImpl(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth) {
    int remaining = length;
    const C* position = text;
    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = 0.0f;
    rect->bottom = 0.0f;
    writer->SetCursor(0.0f, 0.0f);
    do {
        ut::Rect lineRect;
        bool isOver;
        int count = CalcLineRectImpl(&lineRect, writer, position, remaining, maxWidth, &isOver);
        if (isOver) {
            CalcLineRectImpl(&lineRect, writer, L"\n", 1, maxWidth, &isOver);
        }
        position += count;
        remaining -= count;
        rect->left = ut::Min(rect->left, lineRect.left);
        rect->top = ut::Min(rect->top, lineRect.top);
        rect->right = ut::Max(rect->right, lineRect.right);
        rect->bottom = ut::Max(rect->bottom, lineRect.bottom);
    } while (remaining > 0);
}

template <typename C>
void CalcStringRect(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth) {
    ut::TextWriterBase<C> copy = *writer;
    CalcStringRectImpl(rect, &copy, text, length, maxWidth);
}

} // namespace

ut::detail::RuntimeTypeInfo TextBox::typeInfo(&Pane::typeInfo);

TextBox::TextBox(const res::TextBox* file, const ResBlockSet& blocks) : Pane(file) {
    u16 length = file->bufferSize / 2;
    if (length != 0) {
        length = length - 1;
    }
    Init(length);
    if (file->textSize >= 2 && text_ != NULL) {
        const wchar_t* text = detail::AtOffset<wchar_t>(file, file->textOffset);
        const u16 textLength = file->textSize / 2 - 1;
        SetString(text, 0, textLength);
    }
    for (int i = 0; i < 2; i++) {
        textColors_[i] = file->textColors[i];
    }
    fontSize_ = file->fontSize;
    textPosition_ = file->textPosition;
    charSpace_ = file->charSpace;
    lineSpace_ = file->lineSpace;

    const res::Font* fonts = detail::AtOffset<res::Font>(blocks.fonts, sizeof(res::FontList));
    const char* name = detail::AtOffset<char>(fonts, fonts[file->font].nameOffset);
    ut::Font* font = blocks.accessor->GetFont(name);
    if (font != NULL) {
        font_ = font;
    } else {
        void* fontFile = blocks.accessor->GetResource('font', name, NULL);
        if (fontFile != NULL) {
            void* memory = Layout::AllocMemory(sizeof(ut::ResFont));
            if (memory != NULL) {
                ut::ResFont* newFont = new (memory) ut::ResFont();
                newFont->SetResource(fontFile);
                font_ = newFont;
                bits_.isFontOwned = true;
            }
        }
    }

    void* memory = Layout::AllocMemory(sizeof(Material));
    if (memory != NULL) {
        const u32* materials = detail::AtOffset<u32>(blocks.materials, sizeof(res::MaterialList));
        const res::Material* material = detail::AtOffset<res::Material>(blocks.materials, materials[file->material]);
        material_ = new (memory) Material(material, blocks);
    }
}

void TextBox::Init(u16 length) {
    text_ = NULL;
    bufferSize_ = 0;
    length_ = 0;
    font_ = NULL;
    fontSize_ = Size(0.0f, 0.0f);
    SetTextPositionH(1);
    SetTextPositionV(1);
    lineSpace_ = 0.0f;
    charSpace_ = 0.0f;
    tagProcessor_ = NULL;
    memset(&bits_, 0, sizeof(bits_));
    if (length != 0) {
        AllocStringBuffer(length);
    }
}

TextBox::~TextBox() {
    SetFont(NULL);
    if (material_ != NULL && !material_->IsUserAllocated()) {
        material_->~Material();
        Layout::FreeMemory(material_);
        material_ = NULL;
    }
    FreeStringBuffer();
}

// The 4 corners share the 2 colors
ut::Color TextBox::GetVtxColor(u32 index) const {
    return GetTextColor(index / 2);
}

void TextBox::SetVtxColor(u32 index, ut::Color color) {
    SetTextColor(index / 2, color);
}

void TextBox::SetTextColor(u32 end, ut::Color color) {
    textColors_[end] = color;
}

u8 TextBox::GetVtxColorElement(u32 index) const {
    return reinterpret_cast<const u8*>(&textColors_[index / 8])[index % 4];
}

void TextBox::SetVtxColorElement(u32 index, u8 value) {
    reinterpret_cast<u8*>(&textColors_[index / 8])[index % 4] = value;
}

void TextBox::DrawSelf(const DrawInfo& info) {
    if (text_ == NULL || font_ == NULL || material_ == NULL) {
        return;
    }
    LoadMtx(info);

    ut::TextWriterBase<wchar_t> writer;
    writer.SetFont(*font_);
    writer.SetFontSize(fontSize_.width, fontSize_.height);
    writer.SetLineSpace(lineSpace_);
    writer.SetCharSpace(charSpace_);
    ut::Color topColor = detail::MultipleAlpha(textColors_[0], globalAlpha_);
    ut::Color bottomColor = detail::MultipleAlpha(textColors_[1], globalAlpha_);
    writer.SetGradationMode(topColor != bottomColor ? ut::CharWriter::GRADATION_VERTICAL
                                                    : ut::CharWriter::GRADATION_NONE);
    writer.SetTextColor(topColor, bottomColor);
    ut::Color minColor = GetColor(material_->GetTevColor(0));
    ut::Color maxColor = GetColor(material_->GetTevColor(1));
    writer.SetColorMapping(minColor, maxColor);
    if (tagProcessor_ != NULL) {
        writer.SetTagProcessor(tagProcessor_);
    }
    writer.SetupGX();

    ut::Rect rect = GetTextDrawRect(&writer);
    float align = GetTextMagH();
    const wchar_t* text = text_;
    float textWidth = rect.GetWidth();
    writer.SetCursor(rect.left, rect.top);
    for (int remaining = length_; remaining > 0;) {
        float lineWidth;
        bool isOver;
        int count = CalcLineStrNum(&lineWidth, &writer, text, remaining, size_.width, &isOver);
        float offset = align * (textWidth - lineWidth);
        writer.SetCursorX(rect.left + offset);
        writer.Print(text, count);
        if (isOver) {
            writer.Print(L"\n");
        }
        text += count;
        remaining -= count;
    }
}

u16 TextBox::GetStringBufferLength() const {
    if (bufferSize_ == 0) {
        return 0;
    }
    return bufferSize_ / sizeof(wchar_t) - 1;
}

void TextBox::AllocStringBuffer(u16 length) {
    if (length == 0) {
        return;
    }
    u16 newSize = sizeof(wchar_t) * (length + 1);
    if (newSize <= bufferSize_) {
        return;
    }
    FreeStringBuffer();
    text_ = static_cast<wchar_t*>(Layout::AllocMemory(newSize));
    if (text_ != NULL) {
        bufferSize_ = newSize;
    }
}

void TextBox::FreeStringBuffer() {
    if (text_ != NULL) {
        Layout::FreeMemory(text_);
        text_ = NULL;
        bufferSize_ = 0;
    }
}

u16 TextBox::SetString(const wchar_t* text, u16 position) {
    return SetString(text, position, wcslen(text));
}

u16 TextBox::SetString(const wchar_t* text, u16 position, u16 length) {
    if (text_ == NULL) {
        return 0;
    }
    u16 capacity = GetStringBufferLength();
    if (position >= capacity) {
        return 0;
    }
    const u16 count = ut::Min<u16>(length, capacity - position);
    memcpy(&text_[position], text, count * sizeof(wchar_t));
    length_ = position + count;
    text_[length_] = L'\0';
    return count;
}

void TextBox::SetFont(const ut::Font* font) {
    if (bits_.isFontOwned) {
        font_->~Font();
        Layout::FreeMemory(const_cast<ut::Font*>(font_));
        bits_.isFontOwned = false;
    }
    font_ = font;
    if (font_ != NULL) {
        SetFontSize(Size(font_->GetWidth(), font_->GetHeight()));
    } else {
        SetFontSize(Size(0.0f, 0.0f));
    }
}

ut::Rect TextBox::GetTextDrawRect(ut::TextWriterBase<wchar_t>* writer) const {
    ut::Rect rect;
    writer->SetCursor(0.0f, 0.0f);
    CalcStringRect(&rect, writer, text_, length_, size_.width);
    math::VEC2 corner = GetVtxPos();
    rect.MoveTo(corner.x + (size_.width - rect.GetWidth()) * GetTextMagH(),
                corner.y + (size_.height - rect.GetHeight()) * GetTextMagV());
    return rect;
}

float TextBox::GetTextMagH() const {
    float scale = 0.0f;
    switch (GetTextPositionH()) {
    default:
    case 0:
        scale = 0.0f;
        break;
    case 1:
        scale = 0.5f;
        break;
    case 2:
        scale = 1.0f;
        break;
    }
    return scale;
}

float TextBox::GetTextMagV() const {
    float scale = 0.0f;
    switch (GetTextPositionV()) {
    default:
    case 0:
        scale = 0.0f;
        break;
    case 1:
        scale = 0.5f;
        break;
    case 2:
        scale = 1.0f;
        break;
    }
    return scale;
}

} // namespace lyt
} // namespace nw4hbm
