#ifndef GAME_UI_CSTRAPREMINDER_H
#define GAME_UI_CSTRAPREMINDER_H

#include "game/core/CFiber.h"
#include "game/ui/CLayout.h"
#include "game/ui/IStrapReminder.h"

class CStrapReminder : public IStrapReminder {
public:
    CStrapReminder() : isClosed_(false) {}
    virtual ~CStrapReminder() {}

    virtual void Finish();
    virtual void Calc();
    virtual void Draw();

    void Load(bool background);

private:
    void Run();

    CLayout layout_;
    CFiber fiber_;
    bool isClosed_;
};

#endif
