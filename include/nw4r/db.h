#ifndef NW4R_DB_H
#define NW4R_DB_H

#include <stdarg.h>
#include <stddef.h>

#include "nw4r/ut.h"
#include "nw4r/ut_list.h"
#include "revolution/mem.h"

namespace nw4r {
namespace db {

// Keeps texts for some frames and draws them together. The texts live in a heap of its own.
template <typename C> class DbgPrintBase {
public:
    static DbgPrintBase* GetInstance();
    static void Create(void* buffer, u32 size, ut::Color color);
    static void Create(void* buffer, u32 size, const ut::Font* font, ut::Color color);

    void SetFont(const ut::Font* font);
    const ut::Font* GetFont() const;
    void SetColor(GXColor color);
    ut::Color GetColor() const;
    void SetFontSize(float height);
    float GetFontSize() const;
    void SetVisible(bool isVisible);
    bool IsVisible() const;

    void Printf(int x, int y, const C* format, ...);
    void Printf(int x, int y, int frames, const C* format, ...);
    void VPrintf(int x, int y, int frames, const C* format, va_list args);
    void Append(int x, int y, int frames, const C* text, int length) __attribute__((never_inline));
    void PrintfCopy(int x, int y, const C* format, ...);
    void PrintfCopy(int x, int y, int frames, const C* format, ...);
    void VPrintfCopy(int x, int y, int frames, const C* format, va_list args);
    void AppendCopy(int x, int y, int frames, const C* text, int length);

    void Clear();
    void Draw();
    void Draw(int x, int y, int width, int height);

private:
    struct Entry {
        int x;
        int y;
        int frames; // That the text still has
        int length;
        ut::Link link;
        C text[];
    };

    DbgPrintBase(ut::Color color, const ut::Font* font);
    ~DbgPrintBase();

    Entry* GetFirst();
    Entry* GetNext(Entry* entry);
    void Remove(Entry* entry);

    static void CreateHeap(void* buffer, u32 size);
    static void* DestroyHeap();
    static void* operator new(size_t size);
    static void operator delete(void* memory);

    const ut::Font* font_;
    ut::List entries_;
    GXColor color_;
    float fontSize_; // Negative for the size of the font
    bool isVisible_;

    static MEMHeapHandle sHeap;
    static DbgPrintBase* sInstance;
};

} // namespace db
} // namespace nw4r

#endif
