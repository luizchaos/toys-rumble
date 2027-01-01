#include "nw4r/ut.h"

namespace nw4r {
namespace ut {

template <typename C> TagProcessorBase<C>::TagProcessorBase() {}

template <typename C> TagProcessorBase<C>::~TagProcessorBase() {}

template <typename C>
typename TagProcessorBase<C>::Operation TagProcessorBase<C>::Process(u16 character, Context* context) {
    switch (character) {
    case '\n':
        ProcessLinefeed(context);
        return OPERATION_NEXT_LINE;
    case '\t':
        ProcessTab(context);
        return OPERATION_NO_CHAR_SPACE;
    }
    return OPERATION_DEFAULT;
}

template <typename C>
typename TagProcessorBase<C>::Operation TagProcessorBase<C>::CalcRect(Rect* rect, u16 character, Context* context) {
    switch (character) {
    case '\n': {
        const TextWriterBase<C>& writer = *context->writer;
        rect->right = writer.GetCursorX();
        rect->top = writer.GetCursorY();
        ProcessLinefeed(context);
        rect->left = writer.GetCursorX();
        rect->bottom = writer.GetCursorY() + context->writer->GetFontHeight();
        rect->Normalize();
        return OPERATION_NEXT_LINE;
    }
    case '\t': {
        const TextWriterBase<C>& writer = *context->writer;
        rect->left = writer.GetCursorX();
        ProcessTab(context);
        rect->right = writer.GetCursorX();
        rect->top = writer.GetCursorY();
        rect->bottom = rect->top + writer.GetFontHeight();
        rect->Normalize();
        return OPERATION_NO_CHAR_SPACE;
    }
    }
    return OPERATION_DEFAULT;
}

template <typename C> void TagProcessorBase<C>::ProcessLinefeed(Context* context) {
    TextWriterBase<C>& writer = *context->writer;
    const float x = context->originX;
    const float y = writer.GetCursorY() + writer.GetLineHeight();
    writer.SetCursorX(x);
    writer.SetCursorY(y);
}

// Goes to the next column of tabs
template <typename C> void TagProcessorBase<C>::ProcessTab(Context* context) {
    TextWriterBase<C>& writer = *context->writer;
    const int tabWidth = writer.GetTabWidth();
    if (tabWidth <= 0) {
        return;
    }
    const float charWidth = writer.IsWidthFixed() ? writer.GetFixedWidth() : writer.GetFontWidth();
    const float distance = writer.GetCursorX() - context->originX;
    const float tabPixels = tabWidth * charWidth;
    const int tabCount = static_cast<int>(distance / tabPixels) + 1;
    writer.SetCursorX(context->originX + tabPixels * tabCount);
}

template class TagProcessorBase<char>;
template class TagProcessorBase<wchar_t>;

} // namespace ut
} // namespace nw4r
