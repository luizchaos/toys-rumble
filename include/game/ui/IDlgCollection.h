#ifndef GAME_UI_IDLGCOLLECTION_H
#define GAME_UI_IDLGCOLLECTION_H

#include <memory>

#include "game/ui/IDlg.h"

// The list of all the species
class IDlgCollection : public IDlg {
public:
    virtual ~IDlgCollection() {}
    virtual bool IsShown() = 0;
    virtual bool Show(int player) = 0;

    static std::tr1::shared_ptr<IDlgCollection> Create(bool background);
};

#endif
