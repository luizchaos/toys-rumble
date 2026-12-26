#ifndef GAME_UI_ILAYOUTMANAGER_H
#define GAME_UI_ILAYOUTMANAGER_H

#include "game/core/ICalcDraw.h"
#include <memory>

class CLayout;

// Keeps the layouts that the scripts show
class ILayoutManager : public ICalcDraw {
public:
    virtual ~ILayoutManager() {}

    virtual int Add(const std::tr1::shared_ptr<CLayout>& layout) = 0; // Returns the ID
    virtual std::tr1::shared_ptr<CLayout> Get(int id) = 0;
    virtual bool Remove(int id) = 0;

    static std::tr1::shared_ptr<ILayoutManager> Create();
};

#endif
