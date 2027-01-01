#include "revolution/bte_app.h"

static HhKind sKinds[] = {{0x20, 1}, {0x10, 2}, {1, 3}, {0x31, 2}};

const HhConfig gHhDefaultConfig = {4, sKinds, 0x400};
HhConfig* gHhConfig = (HhConfig*)&gHhDefaultConfig;
