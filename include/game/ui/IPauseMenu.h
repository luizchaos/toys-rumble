#ifndef GAME_UI_IPAUSEMENU_H
#define GAME_UI_IPAUSEMENU_H


#include <memory>

#include "game/core/ICalcDraw.h"

struct MapDesc;

// The menu of the + and - buttons during a map
class IPauseMenu : public ICalcDraw {
public:
    virtual ~IPauseMenu() {}
    virtual bool IsOpen() = 0;
    virtual bool TakeScreenshot() = 0;

    static std::tr1::shared_ptr<IPauseMenu> Create(const MapDesc& mapDesc, bool isSimple, int background);
};

#endif
