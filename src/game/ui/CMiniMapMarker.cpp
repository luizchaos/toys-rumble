#include "game/ui/CMiniMapMarker.h"

#include "game/io/l10n_files.h"
#include "game/text/Font.h"

CMiniMapMarker::CMiniMapMarker() : type_(0), pane_(NULL) {}

CMiniMapMarker::~CMiniMapMarker() {}

void CMiniMapMarker::Load(int type, const char* layoutName, bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    type_ = type;
    layout_.Load(gCommonLayoutPaths, layoutName, fonts, background);
    pane_ = layout_.FindPane("root");
}
