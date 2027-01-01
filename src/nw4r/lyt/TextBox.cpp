#include "nw4r/lyt.h"

#include "revolution/gd.h"
#include "revolution/gx.h"
#include "revolution/mtx.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

namespace nw4r {
namespace lyt {

ut::detail::RuntimeTypeInfo TextBox::typeInfo(&Pane::typeInfo);

namespace {

// The writers of texts have Y down, and the layouts have it up
void ReverseYAxis(math::MTX34* matrix) {
    matrix->m[0][1] = -matrix->m[0][1];
    matrix->m[1][1] = -matrix->m[1][1];
    matrix->m[2][1] = -matrix->m[2][1];
}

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
void CalcStringRect(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth);
template <typename C>
int CalcLineStrNum(float* width, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth,
                   bool* isOver);
template <typename C>
int CalcLineRectImpl(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth,
                     bool* isOver);
template <typename C>
void CalcStringRectImpl(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth);

template <typename C>
void CalcStringRect(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth) {
    ut::TextWriterBase<C> copy = *writer;
    CalcStringRectImpl<C>(rect, &copy, text, length, maxWidth);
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
int CalcLineRectImpl(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth,
                     bool* isOver) {
    ut::PrintContext<C> context = {writer, text, 0.0f, 0.0f, 0};
    float x = 0.0f;
    const ut::Font* font = writer->GetFont();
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
    u16 character = reader.Next();
    while (((const C*)reader.GetCurrentPos() - text) <= length) {
        if (character < ' ') {
            typename ut::TagProcessorBase<C>::Operation operation;
            ut::Rect tagRect(x, 0.0f, 0.0f, 0.0f);
            context.text = (const C*)reader.GetCurrentPos();
            context.flags = !hasCharSpace;
            writer->SetCursorX(x);
            operation = writer->GetTagProcessor()->CalcRect(&tagRect, character, &context);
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
        lastPosition = (const C*)reader.GetCurrentPos();
        character = reader.Next();
        lastRect = *rect;
    }

    if (*isOver) {
        if (lastPosition != NULL) {
            *rect = lastRect;
            return lastPosition - text;
        }
    }
    return (const C*)reader.GetCurrentPos() - text;
}

template <typename C>
void CalcStringRectImpl(ut::Rect* rect, ut::TextWriterBase<C>* writer, const C* text, int length, float maxWidth) {
    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = 0.0f;
    rect->bottom = 0.0f;
    writer->SetCursor(0.0f, 0.0f);

    int remaining = length;
    const C* position = text;
    do {
        ut::Rect lineRect;
        bool isOver;
        int count = CalcLineRectImpl(&lineRect, writer, position, remaining, maxWidth, &isOver);
        position += count;
        remaining -= count;
        rect->left = ut::Min(rect->left, lineRect.left);
        rect->top = ut::Min(rect->top, lineRect.top);
        rect->right = ut::Max(rect->right, lineRect.right);
        rect->bottom = ut::Max(rect->bottom, lineRect.bottom);
        if (isOver) {
            CalcLineRectImpl(&lineRect, writer, L"\n", 1, maxWidth, &isOver);
            rect->left = ut::Min(rect->left, lineRect.left);
            rect->top = ut::Min(rect->top, lineRect.top);
            rect->right = ut::Max(rect->right, lineRect.right);
            rect->bottom = ut::Max(rect->bottom, lineRect.bottom);
        }
    } while (remaining > 0);
}

} // namespace

namespace {

// From the forms of CSS, without the '#': gray, gray and alpha, RGB, RGBA (one digit each) and RRGGBB
u32 ExpandBorderColor(u32 color, u32 length) {
    switch (length) {
    case 1:
        color = ((color << 24) | (color << 16) | (color << 8) | 0xF) * 0x11;
        break;
    case 2:
        color = (((color & 0xF0) << 20) | ((color & 0xF0) << 12) | ((color & 0xF0) << 4) | (color & 0xF)) * 0x11;
        break;
    case 3:
        color = (((color & 0xF00) << 16) | ((color & 0xF0) << 12) | ((color & 0xF) << 8) | 0xF) * 0x11;
        break;
    case 4:
        color = (((color & 0xF000) << 12) | ((color & 0xF00) << 8) | ((color & 0xF0) << 4) | (color & 0xF)) * 0x11;
        break;
    case 6:
        color = (color << 8) | 0xFF;
        break;
    }
    return color;
}

} // namespace

TextBox::TextBox(const res::TextBox* file, const ResBlockSet& blocks) : Pane(file), textColors_(), fontSize_() {
    u16 length = file->bufferSize / 2;
    if (length > 0) {
        length -= 1;
    }
    Init(length);
    if (file->textSize >= 2 && text_ != NULL) {
        u16 textLength = file->textSize / 2 - 1;
        const wchar_t* text = detail::AtOffset<wchar_t>(file, file->textOffset);
        SetString(text, 0, textLength);
    }
    textColors_[0] = file->textColors[0];
    textColors_[1] = file->textColors[1];
    fontSize_ = file->fontSize;
    textPosition_ = file->textPosition;
    bits_.alignment = file->textAlignment;
    charSpace_ = file->charSpace;
    lineSpace_ = file->lineSpace;

    int index = file->font;
    const res::Font* fonts = detail::AtOffset<res::Font>(blocks.fonts, sizeof(res::FontList));
    const char* name = detail::AtOffset<char>(fonts, fonts[index].nameOffset);
    ut::Font* font = blocks.accessor->GetFont(name);
    if (font != NULL) {
        font_ = font;
    } else {
        void* fontFile = blocks.accessor->GetResource('font', name, NULL);
        if (fontFile != NULL) {
            ut::ResFont* newFont = Layout::NewObject<ut::ResFont>();
            if (newFont != NULL) {
                bool isLoaded = newFont->SetResource(fontFile);
                font_ = newFont;
                bits_.isFontOwned = true;
            }
        }
    }

    const u32* materials = detail::AtOffset<u32>(blocks.materials, sizeof(res::MaterialList));
    const res::Material* material = detail::AtOffset<res::Material>(blocks.materials, materials[file->material]);
    material_ = Layout::NewObject<Material>(material, blocks);
    changes_ |= CHANGE_ALL;
}

void TextBox::Init(u16 length) {
    text_ = NULL;
    bufferSize_ = 0;
    length_ = 0;
    font_ = NULL;
    fontSize_ = Size(0.0f, 0.0f);
    lineSpace_ = 0.0f;
    charSpace_ = 0.0f;
    tagProcessor_ = NULL;
    SetTextPositionH(1);
    SetTextPositionV(1);
    memset(&bits_, 0, sizeof(bits_));
    if (length != 0) {
        AllocStringBuffer(length);
    }
    drawRectPaneSize_.width = 0.0f;
    drawRectPaneSize_.height = 0.0f;
    borderWidth_ = 0.0f;
    displayListBuffer_ = Layout::NewArray<u32>(DISPLAY_LIST_SIZE / sizeof(u32));
    GDInitGDLObj(&displayList_, displayListBuffer_, DISPLAY_LIST_SIZE);
}

// A width as a number, and one or two colors (top and bottom) as a string
void TextBox::UpdateBorderFromExtUserData() {
    const res::ExtUserData* data = FindExtUserDataByName("border-width");
    if (data != NULL && static_cast<int>(data->type) == res::ExtUserData::TYPE_FLOAT && data->count >= 1) {
        borderWidth_ = *detail::AtOffset<float>(data, data->dataOffset);
    }
    data = FindExtUserDataByName("border-color");
    if (data != NULL && data->type == res::ExtUserData::TYPE_STRING && data->count != 0) {
        const char* text = detail::AtOffset<char>(data, data->dataOffset);
        char* end;
        u32 color = strtoul(text, &end, 16);
        borderColors_[0] = ExpandBorderColor(color, end - text);
        while (*end == ' ') {
            ++end;
        }
        if (*end != '\0') {
            text = end;
            color = strtoul(text, &end, 16);
            u32 length = end - text;
            if (length != 0) {
                borderColors_[1] = ExpandBorderColor(color, length);
            } else {
                borderColors_[1] = borderColors_[0];
            }
        } else {
            borderColors_[1] = borderColors_[0];
        }
        bits_.hasBorder = true;
    }
}

void TextBox::SetExtUserDataList(const res::ExtUserDataList* list) {
    userDataList_ = list;
    UpdateBorderFromExtUserData();
}

TextBox::~TextBox() {
    SetFont(NULL);
    if (material_ != NULL && !material_->IsUserAllocated()) {
        Layout::DeleteObject(material_);
        material_ = NULL;
    }
    FreeStringBuffer();
    Layout::DeletePrimitives(static_cast<u32*>(displayListBuffer_));
}

// The 4 corners share the 2 colors
ut::Color TextBox::GetVtxColor(u32 index) const {
    return textColors_[index / 2];
}

void TextBox::SetVtxColor(u32 index, ut::Color color) {
    SetTextColor(index / 2, color);
}

u8 TextBox::GetVtxColorElement(u32 index) const {
    return reinterpret_cast<const u8*>(textColors_)[((index / 2) & ~3) + (index & 3)];
}

void TextBox::SetVtxColorElement(u32 index, u8 value) {
    reinterpret_cast<u8*>(textColors_)[((index / 2) & ~3) + (index & 3)] = value;
}

ut::Rect TextBox::GetTextDrawRect() const {
    ut::TextWriterBase<wchar_t> writer;
    return GetTextDrawRect(&writer);
}

void TextBox::DrawSelf(const DrawInfo& info) {
    if (text_ == NULL || font_ == NULL || material_ == NULL) {
        return;
    }

    ut::TextWriterBase<wchar_t> writer;
    ut::Rect rect = GetTextDrawRect(&writer);
    ut::Color topColor = detail::MultipleAlpha(textColors_[0], globalAlpha_);
    ut::Color bottomColor = detail::MultipleAlpha(textColors_[1], globalAlpha_);
    writer.SetGradationMode(topColor != bottomColor ? ut::CharWriter::GRADATION_VERTICAL
                                                    : ut::CharWriter::GRADATION_NONE);
    writer.SetTextColor(topColor, bottomColor);
    ut::Color minColor = GetColor(material_->GetTevColor(0));
    ut::Color maxColor = GetColor(material_->GetTevColor(1));
    writer.SetColorMapping(minColor, maxColor);
    GXSetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);

    float align = GetTextAlignMag();
    const wchar_t* text = text_;
    writer.SetCursor(rect.left, -rect.top);
    float textWidth = rect.GetWidth();
    if (tagProcessor_ != NULL || length_ > MAX_DISPLAY_LIST_LENGTH) {
        LoadMtx(info);
        writer.SetupGX();
        int remaining = length_;
        while (remaining > 0) {
            bool isOver;
            float lineWidth;
            int count = CalcLineStrNum(&lineWidth, &writer, text, remaining, size_.width, &isOver);
            writer.SetCursorX(rect.left + align * (textWidth - lineWidth));
            writer.PrintMutable(text, count);
            if (isOver) {
                writer.PrintMutable(L"\n", 1);
            }
            text += count;
            remaining -= count;
        }
    } else {
        if (changes_ != 0) {
            GDSetCurrent(&displayList_);
            GDSetCurrOffset(0);
            int remaining = length_;
            while (remaining > 0) {
                bool isOver;
                float lineWidth;
                int count = CalcLineStrNum(&lineWidth, &writer, text, remaining, size_.width, &isOver);
                writer.SetCursorX(rect.left + align * (textWidth - lineWidth));
                writer.PrintMutableToDisplayList(text, count);
                if (isOver) {
                    writer.PrintMutableToDisplayList(L"\n", 1);
                }
                text += count;
                remaining -= count;
            }
            GDPadCurr32();
            GDFlushCurrToMem();
            GDSetCurrent(NULL);
            changes_ = 0;
        }

        // The border is the same text 8 times, around the real one
        if (borderWidth_ != 0.0f) {
            if (bits_.hasBorder) {
                ut::Color borderTop = detail::MultipleAlpha(borderColors_[0], globalAlpha_);
                ut::Color borderBottom = detail::MultipleAlpha(borderColors_[1], globalAlpha_);
                writer.SetTextColor(borderTop, borderBottom);
            }
            writer.SetupGXForDisplayList();
            math::MTX34 viewMatrix;
            const math::MTX34* matrix;
            if (info.IsMultipleViewMtxOnDraw()) {
                math::MTX34Mult(&viewMatrix, &info.GetViewMtx(), &globalMatrix_);
                matrix = &viewMatrix;
            } else {
                matrix = &globalMatrix_;
            }

            math::MTX34 borderMatrix;
            float directions[3][3] = {
                {-0.707f, 0.0f, 0.707f},
                {-1.0f, 0.0f, 1.0f},
                {-0.707f, 0.0f, 0.707f},
            };
            GXSetCurrentMtx(GX_PNMTX0);
            for (int row = 0; row < 3; ++row) {
                for (int column = 0; column < 3; ++column) {
                    if (row == 1 && column == 1) {
                        continue;
                    }
                    math::VEC3 offset;
                    offset.x = borderWidth_ * directions[column][row];
                    offset.y = borderWidth_ * directions[row][column];
                    offset.z = 0.0f;
                    PSMTXMultVecSR(*matrix, offset, offset);
                    math::MTX34Trans(&borderMatrix, &offset, matrix);
                    ReverseYAxis(&borderMatrix);
                    GXLoadPosMtxImm(borderMatrix, GX_PNMTX0);
                    GXCallDisplayList(displayList_.start, displayList_.ptr - displayList_.start);
                }
            }
            if (bits_.hasBorder) {
                writer.SetTextColor(topColor, bottomColor);
            }
        }
        LoadMtx(info);
        writer.SetupGXForDisplayList();
        GXCallDisplayList(displayList_.start, displayList_.ptr - displayList_.start);
    }
}

void TextBox::AllocStringBuffer(u16 length) {
    if (length == 0) {
        return;
    }
    u32 newLength = length;
    u32 newSize = (length + 1) * sizeof(wchar_t);
    if (newSize > bufferSize_) {
        FreeStringBuffer();
        text_ = Layout::NewArray<wchar_t>(newLength + 1);
        if (text_ != NULL) {
            bufferSize_ = newSize;
        }
    }
}

void TextBox::FreeStringBuffer() {
    if (text_ != NULL) {
        Layout::DeletePrimitives(text_);
        text_ = NULL;
        bufferSize_ = 0;
    }
}

u16 TextBox::SetString(const wchar_t* text, u16 position) {
    return SetStringImpl(text, position, wcslen(text));
}

u16 TextBox::SetString(const wchar_t* text, u16 position, u16 length) {
    return SetStringImpl(text, position, length);
}

u16 TextBox::SetStringImpl(const wchar_t* text, u16 position, u32 length) {
    if (text_ == NULL) {
        return 0;
    }
    u16 capacity = GetStringBufferLength();
    if (position >= capacity) {
        return 0;
    }
    u32 count = ut::Min<u32>(length, capacity - position);
    bool isChanged = false;
    if (memcmp(&text_[position], text, count * sizeof(wchar_t)) != 0) {
        isChanged = true;
        memcpy(&text_[position], text, count * sizeof(wchar_t));
    }
    length_ = position + count;
    if (text_[length_] != L'\0') {
        text_[length_] = L'\0';
        isChanged = true;
    }
    if (isChanged) {
        changes_ |= CHANGE_TEXT;
    }
    return count;
}

const ut::Font* TextBox::GetFont() const {
    return font_;
}

void TextBox::SetFont(const ut::Font* font) {
    if (bits_.isFontOwned) {
        Layout::DeleteObject(const_cast<ut::Font*>(font_));
        bits_.isFontOwned = false;
    }
    font_ = font;
    changes_ |= CHANGE_FONT;
    if (font_ != NULL) {
        SetFontSize(Size(font_->GetWidth(), font_->GetHeight()));
    } else {
        SetFontSize(Size(0.0f, 0.0f));
    }
}

void TextBox::LoadMtx(const DrawInfo& info) {
    math::MTX34 matrix;
    if (info.IsMultipleViewMtxOnDraw()) {
        math::MTX34Mult(&matrix, &info.GetViewMtx(), &globalMatrix_);
    } else {
        math::MTX34Copy(&matrix, &globalMatrix_);
    }
    ReverseYAxis(&matrix);
    GXLoadPosMtxImm(matrix, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
}

ut::Rect TextBox::GetTextDrawRect(ut::TextWriterBase<wchar_t>* writer) const {
    writer->SetCursor(0.0f, 0.0f);
    writer->SetFont(*font_);
    writer->SetFontSize(fontSize_.width, fontSize_.height);
    writer->SetLineSpace(lineSpace_);
    writer->SetCharSpace(charSpace_);
    if (tagProcessor_ != NULL) {
        writer->SetTagProcessor(tagProcessor_);
    }
    if (size_.width != drawRectPaneSize_.width || size_.height != drawRectPaneSize_.height) {
        drawRectPaneSize_ = size_;
        changes_ |= CHANGE_PANE_SIZE;
    }
    if (changes_ != 0) {
        ut::Rect& rect = drawRect_;
        CalcStringRect(&rect, writer, text_, length_, size_.width);
        Size textSize(rect.GetWidth(), rect.GetHeight());
        math::VEC2 corner = GetVtxPos();
        corner.x += (size_.width - textSize.width) * GetTextMagH();
        corner.y -= (size_.height - textSize.height) * GetTextMagV();
        rect.left = corner.x;
        rect.top = corner.y;
        rect.right = corner.x + textSize.width;
        rect.bottom = corner.y - textSize.height;
    }
    return drawRect_;
}

float TextBox::GetTextMagH() const {
    switch (GetTextPositionH()) {
    default:
        return 0.0f;
    case 1:
        return 0.5f;
    case 2:
        return 1.0f;
    }
}

float TextBox::GetTextMagV() const {
    switch (GetTextPositionV()) {
    default:
        return 0.0f;
    case 1:
        return 0.5f;
    case 2:
        return 1.0f;
    }
}

float TextBox::GetTextAlignMag() const {
    switch (bits_.alignment) {
    default:
        return GetTextMagH();
    case 1:
        return 0.0f;
    case 2:
        return 0.5f;
    case 3:
        return 1.0f;
    }
}

} // namespace lyt
} // namespace nw4r
