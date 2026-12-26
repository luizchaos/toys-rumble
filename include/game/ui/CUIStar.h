#ifndef GAME_UI_CUISTAR_H
#define GAME_UI_CUISTAR_H

#include "game/ui/BUILayout.h"

// The stars of a toy
class CUIStar : public BUILayout {
public:
    CUIStar();
    virtual ~CUIStar();

    void SetStars(int count, bool areSpecial);
};

#endif
