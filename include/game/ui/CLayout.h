#ifndef GAME_UI_CLAYOUT_H
#define GAME_UI_CLAYOUT_H

#include "game/core/ICalcDraw.h"
#include "game/text/Font.h"
#include "types.h"
#include <memory>

// A 2D screen from a file. Incomplete: only what the other files use so far.
class CLayout : public ICalcDraw {
public:
    CLayout();
    virtual ~CLayout();

    virtual void Calc();
    virtual void Draw();

    // The files of `paths` end with NULL. The layout comes from the first one that has it.
    void Load(const char* path, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background);
    void Load(const char* const* paths, const char* name, const std::tr1::shared_ptr<FontMap>& fonts, int background);

    // Draws another layout in the place of a pane of this one
    bool AttachLayout(const char* paneName, CLayout* layout);
};

#endif
