#ifndef GAME_TOYS_CPIITEX_H
#define GAME_TOYS_CPIITEX_H

#include <memory>
#include <vector>

#include "game/graphics/COffScreenTexture.h"
#include "game/toys/CPii.h"
#include "nw4r/lyt.h"

class BWorld;
class CPiiPersonalData;

// Draws toys in a texture, for a layout
class CPiiTex {
public:
    CPiiTex(u16 width, u16 height);
    CPiiTex(std::tr1::shared_ptr<CPiiPersonalData> toy, u16 width, u16 height);
    ~CPiiTex();

    void Calc();
    void CalcMtx();
    void CalcView();

    int Add(std::tr1::shared_ptr<CPiiPersonalData> toy); // Returns its index
    u32 GetCount() const { return toys_.size(); }
    void SetVisible(u32 index, bool isVisible);
    bool IsVisible(u32 index) const { return static_cast<BWorldObj*>(toys_[index].get())->IsVisible(); }

    nw4r::lyt::TexMap GetTexMap() const;

private:
    void Init(u16 width, u16 height);
    void AimCamera(); // At the first visible toy

    std::vector<std::tr1::shared_ptr<CPii> > toys_;
    mutable std::tr1::shared_ptr<COffScreenTexture> texture_;
    std::tr1::shared_ptr<BWorld> world_;
};

#endif
