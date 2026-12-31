#ifndef GAME_IO_ISAVEMANAGER_H
#define GAME_IO_ISAVEMANAGER_H

#include <memory>

#include "game/core/ICalcDraw.h"

// Reads and writes the save data in a fiber of its own
class ISaveManager : public ICalcDraw {
public:
    virtual ~ISaveManager() {}

    virtual void Load() = 0; // Waits until the end
    virtual void RequestSave() = 0;
    virtual void RequestSaveWithoutBackup() = 0;
    virtual void RequestCommit() = 0;
    virtual void RequestDelete() = 0;
    virtual bool IsIdle() = 0;

    static ISaveManager* GetInstance();
    static std::tr1::shared_ptr<ISaveManager> Create();
};

#endif
