#ifndef GAME_SESSION_ITITLESESSION_H
#define GAME_SESSION_ITITLESESSION_H

#include "game/session/IGameSession.h"
#include <memory>

// The title, with the choice of a saved game and the options
class ITitleSession : public ISession {
public:
    virtual ~ITitleSession() {}

    static std::tr1::shared_ptr<ITitleSession> Create();
};

#endif
