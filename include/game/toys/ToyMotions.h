#ifndef GAME_TOYS_TOYMOTIONS_H
#define GAME_TOYS_TOYMOTIONS_H

// The motions of the toys have the same index for all the types of bones
struct ToyMotion {
    int id;
    const char* name;
    float speed;
    const char* rootMotionName;
    const char* path; // NULL when the file of the model has the motion
    bool loopsTexture;
    bool hasTexture; // There is also an animation of the textures, with the same name
};

struct ToyMotionSet {
    int boneType;
    ToyMotion motions[3];
};

enum {
    TOY_MOTION_WAIT = 0,
    TOY_MOTION_WALK = 1,
    TOY_MOTION_WALK_END = 2, // Goes from the walk to another motion. Not all the types of bones have it.
    TOY_MOTION_SET_COUNT = 3, // The others are the same for all the types of bones
    TOY_MOTION_JOY = 5,
    TOY_MOTION_LIE = 104, // Without health
    TOY_MOTION_ARRIVE = 109,
};

extern const ToyMotionSet gToyMotionSets[13];
extern const ToyMotion gSharedToyMotions[124];

#endif
