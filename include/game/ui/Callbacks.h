#ifndef GAME_UI_CALLBACKS_H
#define GAME_UI_CALLBACKS_H

#include "game/ui/BUI.h"

// Apart from BUI.h because the place of these bodies changes the order of the data of a file

inline std::tr1::shared_ptr<BUI::Callback> BUI::CallbackList::Add(const Callback& callback) {
    if (callback) {
        std::tr1::shared_ptr<Callback> copy(new Callback(callback));
        if (callbacks_ == NULL) {
            callbacks_ = new List;
        }
        callbacks_->push_back(copy);
        return copy;
    }
    return std::tr1::shared_ptr<Callback>();
}

inline BUI::CallbackList::~CallbackList() {
    delete callbacks_;
}

inline void BUI::CallAll(const CallbackList& callbacks, BUI* argument) {
    callbacks.Call(argument);
}

#endif
