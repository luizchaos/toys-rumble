#ifndef GAME_UI_IDLGPIILIST_H
#define GAME_UI_IDLGPIILIST_H

#include <memory>

#include "game/ui/IDlg.h"

// The list of the toys of the player
class IDlgPiiList : public IDlg {
public:
    virtual ~IDlgPiiList() {}
    virtual int GetKind() = 0; // 0 when it is closed
    virtual bool Show(int player, int kind) = 0;

    static std::tr1::shared_ptr<IDlgPiiList> Create(bool background);
};

#endif
