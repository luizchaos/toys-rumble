#ifndef GAME_UI_IICONCOLLECTION_H
#define GAME_UI_IICONCOLLECTION_H

#include "game/input/IController.h"
#include "nw4r/lyt.h"

// Pictures of the controllers and of their buttons
class IIconCollection {
public:
    virtual nw4r::lyt::TexMap GetControllerIcon(IController::Type type, int channel) = 0;
    virtual nw4r::lyt::TexMap GetControllerIcon(const IController* controller) = 0;
    virtual nw4r::lyt::TexMap GetButtonIcon(IController::Type type, u32 button) = 0;
    virtual nw4r::lyt::TexMap GetButtonIcon(const IController* controller, u32 button) = 0;
};

void CreateIconCollection(bool background);
void FreeIconCollection();
IIconCollection* GetIconCollection();

#endif
