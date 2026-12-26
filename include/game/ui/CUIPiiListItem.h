#ifndef GAME_UI_CUIPIILISTITEM_H
#define GAME_UI_CUIPIILISTITEM_H

#include <memory>

#include "game/ui/IUIListItem.h"
#include "types.h"

class CPiiPersonalData;

// A toy in a list
class CUIPiiListItem : public IUIListItem {
public:
    CUIPiiListItem(std::tr1::shared_ptr<CPiiPersonalData> toy, int player);
    virtual ~CUIPiiListItem();
    virtual bool IsSelectable() const;
    virtual void Update(CUIList* list, CLayout* layout);

    void SetMarkedToSell(bool isMarked);
    void SetInRemote(bool isInRemote);

    const std::tr1::shared_ptr<CPiiPersonalData>& GetToy() const { return toy_; }
    int GetPlayer() const { return player_; }
    u32 GetTypes() const { return types_; }
    u32 GetAttackTypes() const { return attackTypes_; }
    bool IsMarkedToSell() const { return (flags_ & FLAG_MARKED_TO_SELL) != 0; }
    bool IsInRemote() const { return (flags_ & FLAG_IN_REMOTE) != 0; }

private:
    enum Flags {
        FLAG_SELECTABLE = 1 << 0,
        FLAG_MARKED_TO_SELL = 1 << 1,
        FLAG_IN_REMOTE = 1 << 2,
    };

    u32 flags_;
    std::tr1::shared_ptr<CPiiPersonalData> toy_;
    int player_;
    u32 types_; // One bit for each type
    u32 attackTypes_;
};

#endif
