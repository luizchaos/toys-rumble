#include "nw4r/ut.h"

#include "revolution/gd.h"
#include "revolution/gx/GXVertex.h"

namespace nw4r {
namespace ut {

static const float WIDTH_LIMIT_NONE = 3.4028235e38f; // FLT_MAX

template <typename C> C* TextWriterBase<C>::sFormatBuffer;
template <typename C> int TextWriterBase<C>::sFormatBufferSize = 256;
template <typename C> TagProcessorBase<C> TextWriterBase<C>::sDefaultTagProcessor;

template <typename C>
TextWriterBase<C>::TextWriterBase()
    : charSpace_(0.0f), widthLimit_(WIDTH_LIMIT_NONE), lineSpace_(0.0f), tabWidth_(4), drawFlags_(0),
      tagProcessor_(&sDefaultTagProcessor) {}

template <typename C> TextWriterBase<C>::~TextWriterBase() {}

template <typename C> void TextWriterBase<C>::SetLineHeight(float height) {
    const Font* font = GetFont();
    const int lineFeed = font != NULL ? font->GetLineFeed() : 0;
    lineSpace_ = height - lineFeed * GetScaleY();
}

template <typename C> float TextWriterBase<C>::GetLineHeight() const {
    const Font* font = GetFont();
    const int lineFeed = font != NULL ? font->GetLineFeed() : 0;
    return lineSpace_ + GetScaleY() * lineFeed;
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
    C* buffer;
    if (sFormatBuffer != NULL) {
        buffer = sFormatBuffer;
    } else {
        buffer = static_cast<C*>(__alloca(sFormatBufferSize));
    }
    int length = VSNPrintf(buffer, sFormatBufferSize, format, args);
    length = Min(length, sFormatBufferSize - 1);
    CalcStringRect(rect, buffer, length);
}

template <typename C> float TextWriterBase<C>::CalcStringWidth(const C* text, int length) const {
    Rect rect;
    CalcStringRect(&rect, text, length);
    return rect.GetWidth();
}

template <typename C> float TextWriterBase<C>::CalcStringHeight(const C* text, int length) const {
    Rect rect;
    CalcStringRect(&rect, text, length);
    return rect.GetHeight();
}

template <typename C> void TextWriterBase<C>::CalcStringRect(Rect* rect, const C* text, int length) const {
    TextWriterBase<C> writer(*this);
    writer.CalcStringRectImpl(rect, text, length);
}

template <typename C> float TextWriterBase<C>::Printf(const C* format, ...) {
    va_list args;
    va_start(args, format);
    const float width = VPrintf(format, args);
    va_end(args);
    return width;
}

template <typename C> float TextWriterBase<C>::VPrintf(const C* format, va_list args) {
    C* buffer;
    if (sFormatBuffer != NULL) {
        buffer = sFormatBuffer;
    } else {
        buffer = static_cast<C*>(__alloca(sFormatBufferSize));
    }
    int length = VSNPrintf(buffer, sFormatBufferSize, format, args);
    length = Min(length, sFormatBufferSize - 1);
    return Print(buffer, length);
}

template <typename C> float TextWriterBase<C>::Print(const C* text, int length) {
    TextWriterBase<C> writer(*this);
    const float width = writer.PrintImpl(text, length, false);
    SetCursor(writer.GetCursorX(), writer.GetCursorY());
    return width;
}

template <typename C> float TextWriterBase<C>::PrintfMutable(const C* format, ...) {
    va_list args;
    va_start(args, format);
    const float width = VPrintfMutable(format, args);
    va_end(args);
    return width;
}

template <typename C> float TextWriterBase<C>::VPrintfMutable(const C* format, va_list args) {
    C* buffer;
    if (sFormatBuffer != NULL) {
        buffer = sFormatBuffer;
    } else {
        buffer = static_cast<C*>(__alloca(sFormatBufferSize));
    }
    int length = VSNPrintf(buffer, sFormatBufferSize, format, args);
    length = Min(length, sFormatBufferSize - 1);
    return PrintMutable(buffer, length);
}

template <typename C> float TextWriterBase<C>::PrintMutable(const C* text, int length) {
    return PrintImpl(text, length, true);
}

template <typename C> float TextWriterBase<C>::CalcLineWidth(const C* text, int length) {
    Rect rect;
    TextWriterBase<C> writer(*this);
    writer.SetCursor(0.0f, 0.0f);
    writer.CalcLineRectImpl(&rect, &text, length);
    return rect.GetWidth();
}

template <typename C> bool TextWriterBase<C>::CalcLineRectImpl(Rect* rect, const C** text, int length) {
    const C* start = *text;
    const C* end = start + length;
    const bool hasLimit = widthLimit_ < WIDTH_LIMIT_NONE;
    PrintContext<C> context = {this, start};
    float x = 0.0f;
    bool hasCharSpace = false;
    bool isOverLimit = false;
    const C* previous = NULL; // After the last character that fits in the line
    Rect unused;
    CharStrmReader reader = GetFont()->GetCharStrmReader();

    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = Min(0.0f, GetLineHeight());
    rect->bottom = Max(0.0f, GetLineHeight());
    unused = *rect;
    reader.Set(start);
    previous = NULL;
    u16 character = reader.Next();
    while (static_cast<const C*>(reader.GetCurrentPos()) <= end) {
        if (character < ' ') {
            Rect charRect(x, 0.0f, 0.0f, 0.0f);
            context.text = static_cast<const C*>(reader.GetCurrentPos());
            context.flags = hasCharSpace ? 0 : PrintContext<C>::FLAG_NO_CHAR_SPACE;
            SetCursorX(x);
            if (hasLimit && character != '\n' && previous != NULL) {
                PrintContext<C> testContext = context;
                TextWriterBase<C> testWriter(*this);
                Rect testRect;
                testContext.writer = &testWriter;
                tagProcessor_->CalcRect(&testRect, character, &testContext);
                if (testRect.GetWidth() > 0.0f) {
                    if (testWriter.GetCursorX() - context.originX > widthLimit_) {
                        isOverLimit = true;
                        character = '\n';
                        reader.Set(previous);
                        continue;
                    }
                }
            }

            typename TagProcessorBase<C>::Operation operation =
                tagProcessor_->CalcRect(&charRect, character, &context);
            reader.Set(context.text);
            rect->left = Min(rect->left, charRect.left);
            rect->top = Min(rect->top, charRect.top);
            rect->right = Max(rect->right, charRect.right);
            rect->bottom = Max(rect->bottom, charRect.bottom);
            x = GetCursorX();
            if (operation == TagProcessorBase<C>::OPERATION_END) {
                *text += length;
                return false;
            }
            if (operation == TagProcessorBase<C>::OPERATION_NO_CHAR_SPACE) {
                hasCharSpace = false;
            } else if (operation == TagProcessorBase<C>::OPERATION_CHAR_SPACE) {
                hasCharSpace = true;
            } else if (operation == TagProcessorBase<C>::OPERATION_NEXT_LINE) {
                break;
            }
        } else {
            float width = 0.0f;
            if (hasCharSpace) {
                width += GetCharSpace();
            }
            if (IsWidthFixed()) {
                width += GetFixedWidth();
            } else {
                width += GetFont()->GetCharWidth(character) * GetScaleX();
            }
            if (hasLimit && previous != NULL) {
                if (x + width > widthLimit_) {
                    isOverLimit = true;
                    character = '\n';
                    reader.Set(previous);
                    continue;
                }
            }
            x += width;
            rect->left = Min(rect->left, x);
            rect->right = Max(rect->right, x);
            hasCharSpace = true;
        }
        if (hasLimit) {
            previous = static_cast<const C*>(reader.GetCurrentPos());
        }
        character = reader.Next();
    }
    *text = static_cast<const C*>(reader.GetCurrentPos());
    return isOverLimit;
}

template <typename C> void TextWriterBase<C>::CalcStringRectImpl(Rect* rect, const C* text, int length) {
    const C* end = text + length;
    int rest = length;
    rect->left = 0.0f;
    rect->right = 0.0f;
    rect->top = 0.0f;
    rect->bottom = 0.0f;
    SetCursor(0.0f, 0.0f);
    do {
        Rect line;
        CalcLineRectImpl(&line, &text, rest);
        rest = end - text;
        rect->left = Min(rect->left, line.left);
        rect->top = Min(rect->top, line.top);
        rect->right = Max(rect->right, line.right);
        rect->bottom = Max(rect->bottom, line.bottom);
    } while (rest > 0);
}

template <typename C> float TextWriterBase<C>::PrintImpl(const C* text, int length, bool isMutable) {
    float x0 = GetCursorX();
    float y0 = GetCursorY();
    const bool hasLimit = widthLimit_ < WIDTH_LIMIT_NONE;
    const float startX = x0;
    const float startY = y0;
    float adjustmentX = 0.0f;
    float adjustmentY = 0.0f;
    bool hasCharSpace = false;
    const C* previous = text; // After the last character that fits in the line
    const C* lineStart = text;
    float textWidth = AdjustCursor(&x0, &y0, text, length);
    adjustmentX = startX - GetCursorX();
    adjustmentY = startY - GetCursorY();

    PrintContext<C> context = {this, text, x0, y0};
    CharStrmReader reader = GetFont()->GetCharStrmReader();
    reader.Set(text);
    typename TagProcessorBase<C>::Operation operation;
    u16 character = reader.Next();
    while (static_cast<const C*>(reader.GetCurrentPos()) - text <= length) {
        if (character < ' ') {
            context.text = static_cast<const C*>(reader.GetCurrentPos());
            context.flags = hasCharSpace ? 0 : PrintContext<C>::FLAG_NO_CHAR_SPACE;
            if (hasLimit && character != '\n' && previous != lineStart) {
                PrintContext<C> testContext = context;
                TextWriterBase<C> testWriter(*this);
                Rect rect;
                testContext.writer = &testWriter;
                operation = tagProcessor_->CalcRect(&rect, character, &testContext);
                if (rect.GetWidth() > 0.0f && testWriter.GetCursorX() - context.originX > widthLimit_) {
                    character = '\n';
                    reader.Set(previous);
                    continue;
                }
            }

            operation = tagProcessor_->Process(character, &context);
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
                if (hasLimit) {
                    lineStart = static_cast<const C*>(reader.GetCurrentPos());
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
            if (hasLimit && previous != lineStart) {
                const float cursorX = GetCursorX();
                const float space = hasCharSpace ? GetCharSpace() : 0.0f;
                const float width =
                    IsWidthFixed() ? GetFixedWidth() : GetFont()->GetCharWidth(character) * GetScaleX();
                if (cursorX - x0 + space + width > widthLimit_) {
                    character = '\n';
                    reader.Set(previous);
                    continue;
                }
            }
            if (hasCharSpace) {
                MoveCursorX(GetCharSpace());
            }
            hasCharSpace = true;

            Glyph glyph;
            float charWidth;
            float space;
            font_->GetGlyph(&glyph, character);
            if (isWidthFixed_) {
                charWidth = fixedWidth_;
                space = (charWidth - glyph.widths.charWidth * scale_.x) / 2 + (glyph.widths.left * scale_.x);
            } else {
                charWidth = glyph.widths.charWidth * scale_.x;
                space = glyph.widths.left * scale_.x;
            }

            const float x = cursor_.x + space;
            const float y = cursor_.y - font_->GetBaselinePos(character) * scale_.y;
            const float z = cursor_.z;
            const float left = x;
            const float top = y;
            const float right = left + glyph.widths.glyphWidth * scale_.x;
            const float bottom = top + glyph.height * scale_.y;
            const u16 texLeft = static_cast<u32>(glyph.cellX << 15) / glyph.textureWidth;
            const u16 texTop = static_cast<u32>(glyph.cellY << 15) / glyph.textureHeight;
            const u16 texRight = static_cast<u32>((glyph.cellX + glyph.widths.glyphWidth) << 15) / glyph.textureWidth;
            const u16 texBottom = static_cast<u32>((glyph.cellY + glyph.height) << 15) / glyph.textureHeight;
            if (sLoadingTexture.texture != glyph.texture) {
                GXTexObj object;
                GXInitTexObj(&object, glyph.texture, glyph.textureWidth, glyph.textureHeight, glyph.textureFormat,
                             GX_CLAMP, GX_CLAMP, GX_FALSE);
                GXInitTexObjLOD(&object, filter_.atSmall, filter_.atLarge, 0.0f, 0.0f, 0.0f, GX_FALSE, GX_FALSE,
                                GX_ANISO_1);
                GXLoadTexObj(&object, GX_TEXMAP0);
                sLoadingTexture.texture = glyph.texture;
            }

            GXBegin(GX_QUADS, GX_VTXFMT0, 4);
            GXPosition3f32(left, top, z);
            GXColor1u32(vertexColor_.leftTop);
            GXTexCoord2u16(texLeft, texTop);
            GXPosition3f32(right, top, z);
            GXColor1u32(vertexColor_.rightTop);
            GXTexCoord2u16(texRight, texTop);
            GXPosition3f32(right, bottom, z);
            GXColor1u32(vertexColor_.rightBottom);
            GXTexCoord2u16(texRight, texBottom);
            GXPosition3f32(left, bottom, z);
            GXColor1u32(vertexColor_.leftBottom);
            GXTexCoord2u16(texLeft, texBottom);
            GXEnd();
            cursor_.x += charWidth;
        }
        if (hasLimit) {
            previous = static_cast<const C*>(reader.GetCurrentPos());
        }
        character = reader.Next();
    }

    const float width = GetCursorX() - context.originX;
    textWidth = Max(textWidth, width);
    if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_MIDDLE) || IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_BOTTOM)) {
        SetCursorY(startY);
    } else if (isMutable) {
        if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_TOP)) {
            SetCursorY(GetCursorY() - GetFontAscent());
        }
    } else {
        MoveCursorY(adjustmentY);
    }
    return textWidth;
}

template <typename C> float TextWriterBase<C>::PrintToDisplayListImpl(const C* text, int length, bool isMutable) {
    float x0 = GetCursorX();
    float y0 = GetCursorY();
    const bool hasLimit = widthLimit_ < WIDTH_LIMIT_NONE;
    float textWidth;
    const float startX = x0;
    const float startY = y0;
    float adjustmentX = 0.0f;
    float adjustmentY = 0.0f;
    bool hasCharSpace = false;
    const C* previous = text; // After the last character that fits in the line
    const C* lineStart = text;
    textWidth = AdjustCursor(&x0, &y0, text, length);
    adjustmentX = startX - GetCursorX();
    adjustmentY = startY - GetCursorY();

    PrintContext<C> context = {this, text, x0, y0};
    CharStrmReader reader = GetFont()->GetCharStrmReader();
    reader.Set(text);
    typename TagProcessorBase<C>::Operation operation;
    u16 character = reader.Next();
    while (static_cast<const C*>(reader.GetCurrentPos()) - text <= length) {
        if (character < ' ') {
            context.text = static_cast<const C*>(reader.GetCurrentPos());
            context.flags = hasCharSpace ? 0 : PrintContext<C>::FLAG_NO_CHAR_SPACE;
            if (hasLimit && character != '\n' && previous != lineStart) {
                PrintContext<C> testContext = context;
                TextWriterBase<C> testWriter(*this);
                Rect rect;
                testContext.writer = &testWriter;
                operation = tagProcessor_->CalcRect(&rect, character, &testContext);
                if (rect.GetWidth() > 0.0f && testWriter.GetCursorX() - context.originX > widthLimit_) {
                    character = '\n';
                    reader.Set(previous);
                    continue;
                }
            }

            operation = tagProcessor_->Process(character, &context);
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
                if (hasLimit) {
                    lineStart = static_cast<const C*>(reader.GetCurrentPos());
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
            GetCursorY();
            if (hasLimit && previous != lineStart) {
                const float cursorX = GetCursorX();
                const float space = hasCharSpace ? GetCharSpace() : 0.0f;
                const float width =
                    IsWidthFixed() ? GetFixedWidth() : GetFont()->GetCharWidth(character) * GetScaleX();
                if (cursorX - x0 + space + width > widthLimit_) {
                    character = '\n';
                    reader.Set(previous);
                    continue;
                }
            }
            if (hasCharSpace) {
                MoveCursorX(GetCharSpace());
            }
            hasCharSpace = true;

            Glyph glyph;
            float charWidth;
            float space;
            font_->GetGlyph(&glyph, character);
            if (isWidthFixed_) {
                charWidth = fixedWidth_;
                space = (charWidth - glyph.widths.charWidth * scale_.x) / 2 + (glyph.widths.left * scale_.x);
            } else {
                charWidth = glyph.widths.charWidth * scale_.x;
                space = glyph.widths.left * scale_.x;
            }

            const float x = cursor_.x + space;
            const float y = cursor_.y - font_->GetBaselinePos(character) * scale_.y;
            float left;
            float z = cursor_.z;
            z = static_cast<float>(z);
            left = x;
            const float top = y;
            const float right = left + glyph.widths.glyphWidth * scale_.x;
            const float bottom = top + glyph.height * scale_.y;
            const u16 texLeft = static_cast<u32>(glyph.cellX << 15) / glyph.textureWidth;
            const u16 texTop = static_cast<u32>(glyph.cellY << 15) / glyph.textureHeight;
            const u16 texRight = static_cast<u32>((glyph.cellX + glyph.widths.glyphWidth) << 15) / glyph.textureWidth;
            const u16 texBottom = static_cast<u32>((glyph.cellY + glyph.height) << 15) / glyph.textureHeight;
            LoadingTexture loading;
            loading.map = GX_TEXMAP0;
            loading.texture = glyph.texture;
            loading.filter = filter_;
            if (sLoadingTexture.texture != glyph.texture) {
                GDSetTexImgAttr(GX_TEXMAP0, glyph.textureWidth, glyph.textureHeight, glyph.textureFormat);
                GDSetTexCached(GX_TEXMAP0, 0, GX_TEXCACHE_32K, 0x80000, GX_TEXCACHE_32K);
                GDSetTexLookupMode(GX_TEXMAP0, GX_CLAMP, GX_CLAMP, filter_.atSmall, filter_.atLarge, 0.0f, 0.0f, 0.0f,
                                   GX_FALSE, GX_FALSE, GX_ANISO_1);
                GDSetTexCoordScale(GX_TEXCOORD0, glyph.textureWidth, glyph.textureHeight);
                GDSetTexImgPtr(GX_TEXMAP0, glyph.texture);
                sLoadingTexture.texture = glyph.texture;
            }

            GDBegin(GX_QUADS, GX_VTXFMT0, 4);
            GDPosition3f32(left, top, z);
            GDColor1u32(0x00000000);
            GDTexCoord2u16(texLeft, texTop);
            GDPosition3f32(right, top, z);
            GDColor1u32(0x00000000);
            GDTexCoord2u16(texRight, texTop);
            GDPosition3f32(right, bottom, z);
            GDColor1u32(0xFFFFFFFF);
            GDTexCoord2u16(texRight, texBottom);
            GDPosition3f32(left, bottom, z);
            GDColor1u32(0xFFFFFFFF);
            GDTexCoord2u16(texLeft, texBottom);
            GDEnd();
            cursor_.x += charWidth;
        }
        if (hasLimit) {
            previous = static_cast<const C*>(reader.GetCurrentPos());
        }
        character = reader.Next();
    }

    const float width = GetCursorX() - context.originX;
    textWidth = Max(textWidth, width);
    if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_MIDDLE) || IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_BOTTOM)) {
        SetCursorY(startY);
    } else if (isMutable) {
        if (IsDrawFlagSet(ORIGIN_VERTICAL_MASK, ORIGIN_TOP)) {
            SetCursorY(GetCursorY() - GetFontAscent());
        }
    } else {
        MoveCursorY(adjustmentY);
    }
    return textWidth;
}

template <typename C> float TextWriterBase<C>::PrintMutableToDisplayList(const C* text, int length) {
    return PrintToDisplayListImpl(text, length, true);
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
        SetCursorX(*x + (textWidth - CalcLineWidth(text, length)) / 2);
    } else if (IsDrawFlagSet(ALIGN_LINES_MASK, ALIGN_LINES_RIGHT)) {
        SetCursorX(*x + (textWidth - CalcLineWidth(text, length)));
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

template <typename C> bool TextWriterBase<C>::IsDrawFlagSet(u32 mask, u32 flag) const {
    return (drawFlags_ & mask) == flag;
}

template class TextWriterBase<char>;
template class TextWriterBase<wchar_t>;

} // namespace ut
} // namespace nw4r
