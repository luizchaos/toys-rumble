#ifndef GAME_UI_CUITYPE_H
#define GAME_UI_CUITYPE_H

#include "game/ui/BUILayout.h"

// The type of a toy or of an attack, with its color
class CUIType : public BUILayout {
public:
    CUIType();
    virtual ~CUIType();

    void LoadLayout(int background);
    void SetType(int type);
};

#endif
