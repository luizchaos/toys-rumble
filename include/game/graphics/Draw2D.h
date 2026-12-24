#ifndef GAME_GRAPHICS_DRAW2D_H
#define GAME_GRAPHICS_DRAW2D_H

#include "nw4r/ut.h"

// Shapes without texture. Each vertex has a position and a color.
namespace Draw2D {

void SetUpMaterial();
// Also draws over everything and shows both sides
void SetUpOverlayMaterial();

// Positions in pixels, from the top left corner of the screen
void SetUpScreenCoordinates();

void FillRectangle(float x, float y, float width, float height, float z, nw4r::ut::Color color);

} // namespace Draw2D

#endif
