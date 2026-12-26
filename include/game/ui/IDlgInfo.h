#ifndef GAME_UI_IDLGINFO_H
#define GAME_UI_IDLGINFO_H

#include <memory>
#include <wchar.h>

#include "game/ui/IDlg.h"

// Pages of information, with the texts from a script
class IDlgInfo : public IDlg {
public:
    virtual ~IDlgInfo() {}
    virtual bool IsShown() = 0;
    virtual bool Show(int player) = 0;
    virtual void Clear() = 0;
    virtual void SetTitle(int page, const wchar_t* title) = 0;
    virtual void SetLine(int page, unsigned int line, const wchar_t* first,
                         const wchar_t* second, const wchar_t* third) = 0;
    virtual void SetText(int page, unsigned int line, const wchar_t* text) = 0;

    static std::tr1::shared_ptr<IDlgInfo> Create(bool background);
};

#endif
