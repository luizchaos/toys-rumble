#ifndef GAME_TEXT_FONT_H
#define GAME_TEXT_FONT_H

#include "nw4r/ut.h"
#include <map>
#include <memory>
#include <string>

typedef std::map<std::string, std::tr1::shared_ptr<nw4r::ut::Font> > FontMap;

// The fonts of the layouts that do not bring their own. The caller of SetDefaultFonts remains the owner: when it
// deletes them, GetDefaultFonts returns an empty pointer.
void SetDefaultFonts(const std::tr1::weak_ptr<FontMap>& fonts);
std::tr1::shared_ptr<FontMap> GetDefaultFonts();

#endif
