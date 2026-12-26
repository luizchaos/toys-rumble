#ifndef GAME_WORLD_BWORLD_H
#define GAME_WORLD_BWORLD_H

#include <memory>

class BWorldCamera;
class BWorldObj;

// Incomplete. It has the objects, the cameras and the lights of a scene.
class BWorld {
public:
    // Gives an ID to the object. False when the world has no space for it.
    bool Add(std::tr1::shared_ptr<BWorldObj> object);
    BWorldCamera* GetCamera(int index);
};

#endif
