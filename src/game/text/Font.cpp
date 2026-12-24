#include "game/text/Font.h"

static std::tr1::weak_ptr<FontMap> sDefaultFonts;

void SetDefaultFonts(const std::tr1::weak_ptr<FontMap>& fonts) {
    sDefaultFonts = fonts;
}

std::tr1::shared_ptr<FontMap> GetDefaultFonts() {
    return sDefaultFonts.lock();
}
