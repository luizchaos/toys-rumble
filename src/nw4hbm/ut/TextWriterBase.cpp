#include "nw4hbm/ut.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

namespace nw4hbm {
namespace ut {

namespace {

inline int Format(char* buffer, u32 size, const char* format, va_list args) {
    return vsnprintf(buffer, size, format, args);
}

inline int Format(wchar_t* buffer, u32 size, const wchar_t* format, va_list args) {
    return vswprintf(buffer, size, format, args);
}

inline int GetLength(const char* text) {
    return strlen(text);
}

inline int GetLength(const wchar_t* text) {
    return wcslen(text);
}

} // namespace

template <typename C> u32 TextWriterBase<C>::sFormatBufferSize = 256;
template <typename C> C* TextWriterBase<C>::sFormatBuffer;
template <typename C> TagProcessorBase<C> TextWriterBase<C>::sDefaultTagProcessor;

template <typename C>
TextWriterBase<C>::TextWriterBase()
    : charSpace_(0.0f), lineSpace_(0.0f), tabWidth_(4), drawFlags_(0), tagProcessor_(&sDefaultTagProcessor) {}

template <typename C> TextWriterBase<C>::~TextWriterBase() {}

template <typename C> void TextWriterBase<C>::SetLineHeight(float height) {
    const Font* font = GetFont();
    const int lineFeed = font != NULL ? font->GetLineFeed() : 0;
    lineSpace_ = height - lineFeed * GetScaleY();
}

template <typename C> float TextWriterBase<C>::GetLineHeight() const {
    const Font* font = GetFont();
    const int lineFeed = font != NULL ? font->GetLineFeed() : 0;
    return lineSpace_ + lineFeed * GetScaleY();
}

template <typename C> void TextWriterBase<C>::SetLineSpace(float space) {
    lineSpace_ = space;
}

template <typename C> void TextWriterBase<C>::SetCharSpace(float space) {
    charSpace_ = space;
}

template <typename C> float TextWriterBase<C>::GetLineSpace() const {
    return lineSpace_;
}

template <typename C> float TextWriterBase<C>::GetCharSpace() const {
    return charSpace_;
}

template <typename C> void TextWriterBase<C>::SetTabWidth(int width) {
    tabWidth_ = width;
}

template <typename C> int TextWriterBase<C>::GetTabWidth() const {
    return tabWidth_;
}

template <typename C> void TextWriterBase<C>::SetDrawFlag(u32 flags) {
    drawFlags_ = flags;
}

template <typename C> u32 TextWriterBase<C>::GetDrawFlag() const {
    return drawFlags_;
}

template <typename C> void TextWriterBase<C>::SetTagProcessor(TagProcessorBase<C>* processor) {
    tagProcessor_ = processor;
}

template <typename C> void TextWriterBase<C>::ResetTagProcessor() {
    tagProcessor_ = &sDefaultTagProcessor;
}

template <typename C> TagProcessorBase<C>& TextWriterBase<C>::GetTagProcessor() const {
    return *tagProcessor_;
}

template <typename C> float TextWriterBase<C>::CalcFormatStringWidth(const C* format, ...) const {
    Rect rect;
    va_list args;
    va_start(args, format);
    CalcVStringRect(&rect, format, args);
    va_end(args);
    return rect.GetWidth();
}

template <typename C> float TextWriterBase<C>::CalcFormatStringHeight(const C* format, ...) const {
    Rect rect;
    va_list args;
    va_start(args, format);
    CalcVStringRect(&rect, format, args);
    va_end(args);
    return rect.GetHeight();
}

template <typename C> void TextWriterBase<C>::CalcFormatStringRect(Rect* rect, const C* format, ...) const {
    va_list args;
    va_start(args, format);
    CalcVStringRect(rect, format, args);
    va_end(args);
}

// The size of the buffer should be in characters, not in bytes, so a wchar_t text can write after the end of the buffer
template <typename C> void TextWriterBase<C>::CalcVStringRect(Rect* rect, const C* format, va_list args) const {
    C* buffer = sFormatBuffer != NULL ? sFormatBuffer : static_cast<C*>(__alloca(sFormatBufferSize));
    const int length = VSNPrintf(buffer, sFormatBufferSize, format, args);
    CalcStringRect(rect, buffer, length);
}

template <typename C> float TextWriterBase<C>::CalcStringWidth(const C* text, int length) const {
    Rect rect;
    CalcStringRect(&rect, text, length);
    return rect.GetWidth();
}

template <typename C> float TextWriterBase<C>::CalcStringWidth(const C* text) const {
    return CalcStringWidth(text, StrLen(text));
}

template <typename C> float TextWriterBase<C>::CalcStringHeight(const C* text, int length) const {
    Rect rect;
    CalcStringRect(&rect, text, length);
    return rect.GetHeight();
}

template <typename C> float TextWriterBase<C>::CalcStringHeight(const C* text) const {
    return CalcStringHeight(text, StrLen(text));
}

template <typename C> void TextWriterBase<C>::CalcStringRect(Rect* rect, const C* text, int length) const {
    TextWriterBase<C> writer(*this);
    writer.CalcStringRectImpl(rect, text, length);
}

template <typename C> void TextWriterBase<C>::CalcStringRect(Rect* rect, const C* text) const {
    CalcStringRect(rect, text, StrLen(text));
}

template <typename C> float TextWriterBase<C>::Printf(const C* format, ...) {
    va_list args;
    va_start(args, format);
    const float width = VPrintf(format, args);
    va_end(args);
    return width;
}

template <typename C> float TextWriterBase<C>::VPrintf(const C* format, va_list args) {
    C* buffer = sFormatBuffer != NULL ? sFormatBuffer : static_cast<C*>(__alloca(sFormatBufferSize));
    const int length = VSNPrintf(buffer, sFormatBufferSize, format, args);
    const float width = Print(buffer, length);
    return width;
}

template <typename C> float TextWriterBase<C>::Print(const C* text, int length) {
    TextWriterBase<C> writer(*this);
    const float width = writer.PrintImpl(text, length);
    SetCursor(writer.GetCursorX(), writer.GetCursorY());
    return width;
}

template <typename C> float TextWriterBase<C>::Print(const C* text) {
    return Print(text, StrLen(text));
}

template <typename C> C* TextWriterBase<C>::SetBuffer(C* buffer, u32 size) {
    C* oldBuffer = sFormatBuffer;
    sFormatBuffer = buffer;
    sFormatBufferSize = size;
    return oldBuffer;
}

template <typename C> C* TextWriterBase<C>::SetBuffer(u32 size) {
    C* oldBuffer = sFormatBuffer;
    sFormatBuffer = NULL;
    sFormatBufferSize = size;
    return oldBuffer;
}

template <typename C> u32 TextWriterBase<C>::GetBufferSize() {
    return sFormatBufferSize;
}

template <typename C> C* TextWriterBase<C>::GetBuffer() {
    return sFormatBuffer;
}

template <typename C>
int TextWriterBase<C>::VSNPrintf(C* buffer, u32 size, const C* format, va_list args) {
    return Format(buffer, size, format, args);
}

template <typename C> int TextWriterBase<C>::StrLen(const C* text) {
    return GetLength(text);
}

template <typename C> float TextWriterBase<C>::CalcLineWidth(const C* text, int length) {
    Rect rect;
    TextWriterBase<C> writer(*this);
    writer.SetCursor(0.0f, 0.0f);
    writer.CalcLineRectImpl(&rect, text, length);
    return rect.GetWidth();
}

template <typename C> int TextWriterBase<C>::CalcLineRectImpl(Rect* rect, const C* text, int length) {
    PrintContext<C> context = {this, text, 0.0f, 0.0f, 0};
    const Font* font = GetFont();
    float x = 0.0f;
    bool hasCharSpace = false;
    CharStrmReader reader = font->GetCharStrmReader();

    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = Min(0.0f, GetLineHeight());
    rect->bottom = Max(0.0f, GetLineHeight());
    reader.Set(text);
    for (u16 character = reader.Next(); static_cast<const C*>(reader.GetCurrentPos()) - text <= length;
         character = reader.Next()) {
        if (character < ' ') {
            typename TagProcessorBase<C>::Operation operation;
            Rect charRect(x, 0.0f, 0.0f, 0.0f);
            context.text = static_cast<const C*>(reader.GetCurrentPos());
            context.flags = hasCharSpace ? 0 : PrintContext<C>::FLAG_NO_CHAR_SPACE;
            SetCursorX(x);
            operation = tagProcessor_->CalcRect(&charRect, character, &context);
            reader.Set(context.text);
            rect->left = Min(rect->left, charRect.left);
            rect->top = Min(rect->top, charRect.top);
            rect->right = Max(rect->right, charRect.right);
            rect->bottom = Max(rect->bottom, charRect.bottom);
            x = GetCursorX();
            if (operation == TagProcessorBase<C>::OPERATION_END) {
                return length;
            } else if (operation == TagProcessorBase<C>::OPERATION_NO_CHAR_SPACE) {
                hasCharSpace = false;
            } else if (operation == TagProcessorBase<C>::OPERATION_CHAR_SPACE) {
                hasCharSpace = true;
            } else if (operation == TagProcessorBase<C>::OPERATION_NEXT_LINE) {
                break;
            }
        } else {
            if (hasCharSpace) {
                x += GetCharSpace();
            }
            hasCharSpace = true;
            if (IsWidthFixed()) {
                x += GetFixedWidth();
            } else {
                x += GetFont()->GetCharWidth(character) * GetScaleX();
            }
            rect->left = Min(rect->left, x);
            rect->right = Max(rect->right, x);
        }
    }
    return static_cast<const C*>(reader.GetCurrentPos()) - text;
}

template <typename C> void TextWriterBase<C>::CalcStringRectImpl(Rect* rect, const C* text, int length) {
    int rest = length;
    const C* position = text;
    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = 0.0f;
    rect->bottom = 0.0f;
    SetCursor(0.0f, 0.0f);
    do {
        Rect line;
        const int count = CalcLineRectImpl(&line, position, rest);
        position += count;
        rest -= count;
        rect->left = Min(rect->left, line.left);
        rect->top = Min(rect->top, line.top);
        rect->right = Max(rect->right, line.right);
        rect->bottom = Max(rect->bottom, line.bottom);
    } while (rest > 0);
}

template <typename C> float TextWriterBase<C>::PrintImpl(const C* text, int length) {
    float x0 = GetCursorX();
    float y0 = GetCursorY();
    const float startX = x0;
    const float startY = y0;
    float adjustmentX = 0.0f;
    float adjustmentY = 0.0f;
    float textWidth = 0.0f;
    bool hasCharSpace = false;
    textWidth = AdjustCursor(&x0, &y0, text, length);
    adjustmentX = startX - GetCursorX();
    adjustmentY = startY - GetCursorY();

    PrintContext<C> context = {this, text, x0, y0, 0};
    CharStrmReader reader = GetFont()->GetCharStrmReader();
    reader.Set(text);
    for (u16 character = reader.Next(); static_cast<const C*>(reader.GetCurrentPos()) - text <= length;
         character = reader.Next()) {
        if (character < ' ') {
            context.text = static_cast<const C*>(reader.GetCurrentPos());
            context.flags = hasCharSpace ? 0 : PrintContext<C>::FLAG_NO_CHAR_SPACE;
            typename TagProcessorBase<C>::Operation operation = tagProcessor_->Process(character, &context);
            if (operation == TagProcessorBase<C>::OPERATION_NEXT_LINE) {
                if (IsDrawFlagSet(ALIGN_LINES_MASK, ALIGN_LINES_CENTER)) {
                    const int rest = length - (context.text - text);
                    const float width = CalcLineWidth(context.text, rest);
                    const float offset = (textWidth - width) / 2.0f;
                    SetCursorX(context.originX + offset);
                } else if (IsDrawFlagSet(ALIGN_LINES_MASK, ALIGN_LINES_RIGHT)) {
                    const int rest = length - (context.text - text);
                    const float width = CalcLineWidth(context.text, rest);
                    const float offset = textWidth - width;
                    SetCursorX(context.originX + offset);
                } else {
                    const float width = GetCursorX() - context.originX;
                    textWidth = Max(textWidth, width);
                    SetCursorX(context.originX);
                }
                hasCharSpace = false;
            } else if (operation == TagProcessorBase<C>::OPERATION_NO_CHAR_SPACE) {
                hasCharSpace = false;
            } else if (operation == TagProcessorBase<C>::OPERATION_CHAR_SPACE) {
                hasCharSpace = true;
            } else if (operation == TagProcessorBase<C>::OPERATION_END) {
                break;
            }
            reader.Set(context.text);
        } else {
            const float y = GetCursorY();
            if (hasCharSpace) {
                MoveCursorX(GetCharSpace());
            }
            hasCharSpace = true;
            {
                const Font* font = GetFont();
                const float ascent = -font->GetBaselinePos() * GetScaleY();
                MoveCursorY(ascent);
            }
            CharWriter::Print(character);
            SetCursorY(y);
        }
    }

    if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_MIDDLE) || IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_BOTTOM)) {
        SetCursorY(startY);
    } else {
        MoveCursorY(adjustmentY);
    }
    return textWidth;
}

// Moves the cursor from the origin of the text to the start of its first line. Returns the width of the text.
template <typename C> float TextWriterBase<C>::AdjustCursor(float* x, float* y, const C* text, int length) {
    float textWidth = 0.0f;
    float textHeight = 0.0f;
    if (!IsDrawFlagSet(ALL_MASK, ORIGIN_BASELINE) && !IsDrawFlagSet(ALL_MASK, ORIGIN_TOP)) {
        Rect rect;
        CalcStringRect(&rect, text, length);
        textWidth = rect.left + rect.right;
        textHeight = rect.top + rect.bottom;
    }

    if (IsDrawFlagSet(ORIGIN_HORIZONTAL_MASK, ORIGIN_CENTER)) {
        *x -= textWidth / 2;
    } else if (IsDrawFlagSet(ORIGIN_HORIZONTAL_MASK, ORIGIN_RIGHT)) {
        *x -= textWidth;
    }
    if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_MIDDLE)) {
        *y -= textHeight / 2;
    } else if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_BOTTOM)) {
        *y -= textHeight;
    }

    if (IsDrawFlagSet(ALIGN_LINES_MASK, ALIGN_LINES_CENTER)) {
        const float width = CalcLineWidth(text, length);
        const float offset = (textWidth - width) / 2;
        SetCursorX(*x + offset);
    } else if (IsDrawFlagSet(ALIGN_LINES_MASK, ALIGN_LINES_RIGHT)) {
        const float width = CalcLineWidth(text, length);
        const float offset = textWidth - width;
        SetCursorX(*x + offset);
    } else {
        SetCursorX(*x);
    }
    if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_BASELINE)) {
        SetCursorY(*y);
    } else {
        SetCursorY(*y + GetFontAscent());
    }
    return textWidth;
}

template class TextWriterBase<char>;
template class TextWriterBase<wchar_t>;

} // namespace ut
} // namespace nw4hbm
