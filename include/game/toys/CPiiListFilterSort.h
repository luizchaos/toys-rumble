#ifndef GAME_TOYS_CPIILISTFILTERSORT_H
#define GAME_TOYS_CPIILISTFILTERSORT_H

#include "types.h"
#include <functional>
#include <memory>
#include <vector>

class BUI;
class CPiiPersonalData;
class CUIList;
class CUIManager;
class CUIPiiListItem;

// Which toys a list shows, and in which order. The player chooses both in menus.
class CPiiListFilterSort {
public:
    typedef std::vector<std::tr1::shared_ptr<CUIPiiListItem> > Items;
    // Called with the new choice, and also with the one under the cursor
    typedef std::tr1::function<void(const CPiiListFilterSort*)> Callback;

    enum FilterType {
        FILTER_NONE,
        FILTER_TYPE,
        FILTER_ATTACK_TYPE,
        FILTER_TITLE,
        FILTER_OWNER,
    };

    enum Order {
        ORDER_FAVORITES,
        ORDER_STRONGEST,
        ORDER_WEAKEST,
        ORDER_NEWEST,
        ORDER_OLDEST,
        ORDER_NAME,
        ORDER_SPECIES,
        ORDER_COUNT,
    };

    CPiiListFilterSort();
    ~CPiiListFilterSort();

    // Puts the toys in the list
    void Apply(std::tr1::shared_ptr<CUIList> list, Items& items, int player);
    // Returns if the player changed something. Only a fiber can call this.
    bool RunMenus(std::tr1::shared_ptr<CUIManager> manager, int player, Items& items, Callback callback);

private:
    bool ChooseFilter(std::tr1::shared_ptr<CUIManager> manager, int player, Items& items, const Callback& callback);
    bool ChooseType(bool isOfToy, std::tr1::shared_ptr<CUIManager> manager, int player, Items& items,
                    const Callback& callback);
    bool ChooseTitle(std::tr1::shared_ptr<CUIManager> manager, int player, Items& items, const Callback& callback);
    bool ChooseOwner(std::tr1::shared_ptr<CUIManager> manager, int player, const Callback& callback);
    bool ChooseOrder(std::tr1::shared_ptr<CUIManager> manager, int player, const Callback& callback);

    void OnSelectType(BUI* menu, FilterType filter, const Callback& callback);
    void OnSelectTitle(BUI* menu, const Callback& callback);
    void OnSelectOwner(BUI* menu, const Callback& callback);
    void OnSelectOrder(BUI* menu, const Callback& callback);

    void Sort(Items& items, int player);

    FilterType filter_;
    int type_;
    int title_;
    int isOfOthers_;
    int order_;
    std::tr1::shared_ptr<CPiiPersonalData> toy_; // Not used
    int player_;                                 // Not used
};

#endif
