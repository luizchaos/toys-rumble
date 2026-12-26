#ifndef GAME_UI_IDISCONMSG_H
#define GAME_UI_IDISCONMSG_H

#include "game/core/ICalcDraw.h"
#include <memory>

// Stops the game while a controller is missing, and tells the player which one
class IDisconMsg : public ICalcDraw {
public:
    // The message does not appear while an object of this class exists
    class CDisable {
    public:
        explicit CDisable(IDisconMsg* message) : message_(message) { message->AddDisableCount(1); }
        ~CDisable() { message_->AddDisableCount(-1); }

    private:
        IDisconMsg* message_;
    };

    virtual bool IsOpen() const = 0;
    virtual bool IsEnabled() const = 0;
    virtual void AddDisableCount(int count) = 0;
};

std::tr1::shared_ptr<IDisconMsg> CreateDisconMsg(bool background);

#endif
