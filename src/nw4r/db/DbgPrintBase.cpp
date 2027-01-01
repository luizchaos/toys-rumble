#include "nw4r/db.h"

#include <stdio.h>
#include <string.h>
#include <wchar.h>

#include "revolution/mtx.h"

namespace nw4r {
namespace db {

inline int Format(char* buffer, u32 size, const char* format, va_list args) {
    return vsnprintf(buffer, size, format, args);
}

inline int Format(wchar_t* buffer, u32 size, const wchar_t* format, va_list args) {
    return vswprintf(buffer, size, format, args);
}

template <typename C> MEMHeapHandle DbgPrintBase<C>::sHeap;
template <typename C> DbgPrintBase<C>* DbgPrintBase<C>::sInstance;

template <typename C> DbgPrintBase<C>* DbgPrintBase<C>::GetInstance() {
    return sInstance;
}

template <typename C> void DbgPrintBase<C>::Create(void* buffer, u32 size, ut::Color color) {
    CreateHeap(buffer, size);
    sInstance = new DbgPrintBase(color, NULL);
}

template <typename C> void DbgPrintBase<C>::Create(void* buffer, u32 size, const ut::Font* font, ut::Color color) {
    CreateHeap(buffer, size);
    sInstance = new DbgPrintBase(color, font);
}

template <typename C> void DbgPrintBase<C>::SetFont(const ut::Font* font) {
    font_ = font;
}

template <typename C> const ut::Font* DbgPrintBase<C>::GetFont() const {
    return font_;
}

template <typename C> void DbgPrintBase<C>::SetColor(GXColor color) {
    color_ = color;
}

template <typename C> ut::Color DbgPrintBase<C>::GetColor() const {
    return color_;
}

template <typename C> void DbgPrintBase<C>::SetFontSize(float height) {
    fontSize_ = height;
}

template <typename C> float DbgPrintBase<C>::GetFontSize() const {
    return fontSize_;
}

template <typename C> void DbgPrintBase<C>::SetVisible(bool isVisible) {
    isVisible_ = isVisible;
}

template <typename C> bool DbgPrintBase<C>::IsVisible() const {
    return isVisible_;
}

template <typename C> void DbgPrintBase<C>::Printf(int x, int y, const C* format, ...) {
    va_list args;
    va_start(args, format);
    C* buffer;
    const u32 size = (MEMGetAllocatableSizeForExpHeapEx(sHeap, 4) - sizeof(DbgPrintBase)) / 2;
    MEMSetGroupIDForExpHeap(sHeap, 0);
    buffer = static_cast<C*>(MEMAllocFromExpHeapEx(sHeap, size, -4));
    if (buffer != NULL) {
        const int length = Format(buffer, size, format, args);
        Append(x, y, 1, buffer, length);
        MEMFreeToExpHeap(sHeap, buffer);
    }
    va_end(args);
}

template <typename C> void DbgPrintBase<C>::Printf(int x, int y, int frames, const C* format, ...) {
    va_list args;
    va_start(args, format);
    const int alignment = frames == 1 ? -4 : 4;
    const u32 size = (MEMGetAllocatableSizeForExpHeapEx(sHeap, 4) - sizeof(DbgPrintBase)) / 2;
    MEMSetGroupIDForExpHeap(sHeap, 0);
    C* buffer = static_cast<C*>(MEMAllocFromExpHeapEx(sHeap, size, alignment));
    if (buffer != NULL) {
        const int length = Format(buffer, size, format, args);
        Append(x, y, frames, buffer, length);
        MEMFreeToExpHeap(sHeap, buffer);
    }
    va_end(args);
}

template <typename C> void DbgPrintBase<C>::VPrintf(int x, int y, int frames, const C* format, va_list args) {
    const int alignment = frames == 1 ? -4 : 4;
    const u32 size = (MEMGetAllocatableSizeForExpHeapEx(sHeap, 4) - sizeof(DbgPrintBase)) / 2;
    MEMSetGroupIDForExpHeap(sHeap, 0);
    C* buffer = static_cast<C*>(MEMAllocFromExpHeapEx(sHeap, size, alignment));
    if (buffer != NULL) {
        const int length = Format(buffer, size, format, args);
        Append(x, y, frames, buffer, length);
        MEMFreeToExpHeap(sHeap, buffer);
    }
}

// The entry should have the size of the text in bytes, so a wchar_t text can write after the end of its entry
template <typename C> void DbgPrintBase<C>::Append(int x, int y, int frames, const C* text, int length) {
    const u32 size = sizeof(Entry) + length;
    const int alignment = frames == 1 ? 4 : -4;
    MEMSetGroupIDForExpHeap(sHeap, 0);
    Entry* entry = static_cast<Entry*>(MEMAllocFromExpHeapEx(sHeap, size, alignment));
    if (entry != NULL) {
        entry->x = x;
        entry->y = y;
        entry->frames = frames;
        entry->length = length;
        memcpy(entry->text, text, length);
        ut::List_Append(&entries_, entry);
    }
}

template <typename C> void DbgPrintBase<C>::PrintfCopy(int x, int y, const C* format, ...) {
    va_list args;
    va_start(args, format);
    C* buffer;
    const u32 size = (MEMGetAllocatableSizeForExpHeapEx(sHeap, 4) - sizeof(DbgPrintBase)) / 2;
    MEMSetGroupIDForExpHeap(sHeap, 0);
    buffer = static_cast<C*>(MEMAllocFromExpHeapEx(sHeap, size, -4));
    if (buffer != NULL) {
        const int length = Format(buffer, size, format, args);
        Append(x, y, 1, buffer, length);
        MEMFreeToExpHeap(sHeap, buffer);
    }
    va_end(args);
}

template <typename C> void DbgPrintBase<C>::PrintfCopy(int x, int y, int frames, const C* format, ...) {
    va_list args;
    va_start(args, format);
    const int alignment = frames == 1 ? -4 : 4;
    const u32 size = (MEMGetAllocatableSizeForExpHeapEx(sHeap, 4) - sizeof(DbgPrintBase)) / 2;
    MEMSetGroupIDForExpHeap(sHeap, 0);
    C* buffer = static_cast<C*>(MEMAllocFromExpHeapEx(sHeap, size, alignment));
    if (buffer != NULL) {
        const int length = Format(buffer, size, format, args);
        Append(x, y, frames, buffer, length);
        MEMFreeToExpHeap(sHeap, buffer);
    }
    va_end(args);
}

template <typename C> void DbgPrintBase<C>::VPrintfCopy(int x, int y, int frames, const C* format, va_list args) {
    VPrintf(x, y, frames, format, args);
}

template <typename C> void DbgPrintBase<C>::AppendCopy(int x, int y, int frames, const C* text, int length) {
    Append(x, y, frames, text, length);
}

template <typename C> void DbgPrintBase<C>::Clear() {
    if (sHeap != NULL) {
        Entry* entry = GetFirst();
        while (entry != NULL) {
            Entry* next = GetNext(entry);
            Remove(entry);
            entry = next;
        }
    }
    ut::List_Init(&entries_, offsetof(Entry, link));
}

template <typename C> void DbgPrintBase<C>::Draw() {
    ut::TextWriterBase<C> writer;
    if (font_ == NULL) {
        return;
    }
    writer.SetFont(*font_);
    writer.SetTextColor(color_);
    if (fontSize_ >= 0.0f) {
        writer.SetFontSize(fontSize_);
    }
    writer.SetupGX();

    Entry* entry = GetFirst();
    while (entry != NULL) {
        Entry* next = GetNext(entry);
        if (isVisible_) {
            writer.SetCursor(entry->x, entry->y);
            writer.Print(entry->text, entry->length);
        }
        if (--entry->frames <= 0) {
            Remove(entry);
        }
        entry = next;
    }
}

template <typename C> void DbgPrintBase<C>::Draw(int x, int y, int width, int height) {
    Mtx44 projection;
    Mtx model;
    const float left = x;
    const float top = y;
    const float right = x + width;
    const float bottom = y + height;
    C_MTXOrtho(projection, top, bottom, left, right, 0.0f, 1.0f);
    GXSetProjection(projection, GX_ORTHOGRAPHIC);
    PSMTXIdentity(model);
    GXLoadPosMtxImm(model, GX_PNMTX0);
    GXSetCurrentMtx(GX_PNMTX0);
    Draw();
}

template <typename C>
DbgPrintBase<C>::DbgPrintBase(ut::Color color, const ut::Font* font)
    : font_(font), color_(color), fontSize_(-1.0f), isVisible_(true) {
    ut::List_Init(&entries_, offsetof(Entry, link));
}

template <typename C> DbgPrintBase<C>::~DbgPrintBase() {}

template <typename C> typename DbgPrintBase<C>::Entry* DbgPrintBase<C>::GetFirst() {
    return static_cast<Entry*>(ut::List_GetNext(&entries_, NULL));
}

template <typename C> typename DbgPrintBase<C>::Entry* DbgPrintBase<C>::GetNext(Entry* entry) {
    return static_cast<Entry*>(ut::List_GetNext(&entries_, entry));
}

template <typename C> void DbgPrintBase<C>::Remove(Entry* entry) {
    ut::List_Remove(&entries_, entry);
    MEMFreeToExpHeap(sHeap, entry);
}

template <typename C> void DbgPrintBase<C>::CreateHeap(void* buffer, u32 size) {
    sHeap = MEMCreateExpHeapEx(buffer, size, 0);
}

template <typename C> void* DbgPrintBase<C>::DestroyHeap() {
    void* buffer = NULL;
    if (sHeap != NULL) {
        delete sInstance;
        buffer = sHeap;
        MEMDestroyExpHeap(sHeap);
        sHeap = NULL;
        sInstance = NULL;
    }
    return buffer;
}

template <typename C> void* DbgPrintBase<C>::operator new(size_t size) {
    MEMSetGroupIDForExpHeap(sHeap, 0);
    return MEMAllocFromExpHeapEx(sHeap, size, 4);
}

template <typename C> void DbgPrintBase<C>::operator delete(void* memory) {
    MEMFreeToExpHeap(sHeap, memory);
}

template class DbgPrintBase<char>;
template class DbgPrintBase<wchar_t>;

} // namespace db
} // namespace nw4r
