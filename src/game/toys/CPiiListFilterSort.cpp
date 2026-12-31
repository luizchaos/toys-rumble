#include "game/toys/CPiiListFilterSort.h"

#include <algorithm>
#include <vector>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/input/IController.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/CMsgRes.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/ui/CUIList.h"
#include "game/ui/CUIMenu.h"
#include "game/ui/CUIMenuItem.h"
#include "game/ui/CUIPiiListItem.h"
#include "game/ui/Callbacks.h"
#include "game/ui/IPauseMenu.h"
#include "game/world/IGameMap.h"

typedef std::tr1::shared_ptr<CUIPiiListItem> ItemPtr;

enum {
    SOUND_OPEN = 9,
    TITLE_COUNT = 44,
};

// Negative when the first value is the smallest one, and positive when it is the largest one
template <typename T> int CompareValues(T a, T b) {
    if (a < b) {
        return -1;
    }
    return b < a;
}

template <typename T> int Compare(const T& a, const T& b) {
    if (a < b) {
        return -1;
    }
    return b < a;
}

inline int Reverse(int result) {
    return result != 0 ? -result : 0;
}

inline bool IsStronger(const CPiiPersonalData* a, const CPiiPersonalData* b) {
    int result = CompareValues(a->GetBattlePoints(), b->GetBattlePoints());
    if (result != 0) {
        return result > 0;
    }
    result = CompareValues(a->GetTime(), b->GetTime());
    if (result != 0) {
        return result > 0;
    }
    return b->GetID() < a->GetID();
}

inline int CompareNames(const PiiSpeciesData* a, const PiiSpeciesData* b) {
    if (a == b) {
        return 0;
    }
    const wchar_t* nameA = a->GetName();
    const wchar_t* nameB = b->GetName();
    if (nameA == nameB) {
        return 0;
    }
    return CompareText(nameA, nameB);
}

inline bool IsItemStronger(const ItemPtr& a, const ItemPtr& b) {
    return IsStronger(a->GetToy().get(), b->GetToy().get());
}

// Each function below says if an item comes before another one. The toys whose ability is still hidden come first.
bool SortFavorites(const ItemPtr& a, const ItemPtr& b) {
    const CPiiPersonalData* toyA = a->GetToy().get();
    const CPiiPersonalData* toyB = b->GetToy().get();
    int result = CompareValues(int(toyA->IsAbilityHidden()), int(toyB->IsAbilityHidden()));
    if (result != 0) {
        result = -result;
    } else {
        result = Reverse(CompareValues(int(toyA->IsFavorite()), int(toyB->IsFavorite())));
    }
    if (result != 0) {
        return result < 0;
    }
    if ((result = CompareValues(toyA->GetBattlePoints(), toyB->GetBattlePoints())) != 0 ||
        (result = CompareValues(toyA->GetTime(), toyB->GetTime())) != 0) {
        return result > 0;
    }
    return toyB->GetID() < toyA->GetID();
}

bool SortOldest(const ItemPtr& a, const ItemPtr& b) {
    const CPiiPersonalData* toyA = a->GetToy().get();
    const CPiiPersonalData* toyB = b->GetToy().get();
    int result = Compare(toyA->GetTime(), toyB->GetTime());
    if (result != 0) {
        return result < 0;
    }
    return toyA->GetID() < toyB->GetID();
}

bool SortNewest(const ItemPtr& a, const ItemPtr& b) {
    const CPiiPersonalData* toyA = a->GetToy().get();
    const CPiiPersonalData* toyB = b->GetToy().get();
    int result = Compare(toyA->GetTime(), toyB->GetTime());
    if (result != 0) {
        return result > 0;
    }
    return toyB->GetID() < toyA->GetID();
}

bool SortStrongest(const ItemPtr& a, const ItemPtr& b) {
    int pointsA = a->GetToy()->GetBattlePoints();
    int pointsB = b->GetToy()->GetBattlePoints();
    const CPiiPersonalData* toyA = a->GetToy().get();
    const CPiiPersonalData* toyB = b->GetToy().get();
    int result = CompareValues(pointsA, pointsB);
    if (result != 0) {
        return result > 0;
    }
    result = Compare(toyA->GetTime(), toyB->GetTime());
    if (result != 0) {
        return result > 0;
    }
    return toyB->GetID() < toyA->GetID();
}

bool SortWeakest(const ItemPtr& a, const ItemPtr& b) {
    int pointsA = a->GetToy()->GetBattlePoints();
    int pointsB = b->GetToy()->GetBattlePoints();
    const CPiiPersonalData* toyA = a->GetToy().get();
    const CPiiPersonalData* toyB = b->GetToy().get();
    int result = CompareValues(pointsA, pointsB);
    if (result != 0) {
        return result < 0;
    }
    result = Compare(toyA->GetTime(), toyB->GetTime());
    if (result != 0) {
        return result < 0;
    }
    return toyA->GetID() < toyB->GetID();
}

bool SortNames(const ItemPtr& a, const ItemPtr& b) {
    const PiiSpeciesData* speciesA = a->GetToy()->GetSpeciesData();
    const PiiSpeciesData* speciesB = b->GetToy()->GetSpeciesData();
    int result = CompareNames(speciesA, speciesB);
    if (result != 0) {
        return result < 0;
    }
    return SortStrongest(a, b);
}

bool SortSpecies(const ItemPtr& a, const ItemPtr& b) {
    const PiiSpeciesData* speciesA = a->GetToy()->GetSpeciesData();
    const PiiSpeciesData* speciesB = b->GetToy()->GetSpeciesData();
    int result = Compare(speciesA, speciesB);
    if (result != 0) {
        return result < 0;
    }
    return IsItemStronger(a, b);
}

enum TypeBit {
    TYPE_BIT_FIRST = 0,
    TYPE_BIT_LAST = 31,
};

static bool HasType(CPiiListFilterSort::Items& items, int type) {
    TypeBit bit = static_cast<TypeBit>(type);
    u32 mask = 1 << bit;
    for (CPiiListFilterSort::Items::iterator it = items.begin(); it != items.end(); ++it) {
        if (mask & (*it)->GetTypes()) {
            return true;
        }
    }
    return false;
}

static bool HasAttackType(CPiiListFilterSort::Items& items, int type) {
    TypeBit bit = static_cast<TypeBit>(type);
    u32 mask = 1 << bit;
    for (CPiiListFilterSort::Items::iterator it = items.begin(); it != items.end(); ++it) {
        if (mask & (*it)->GetAttackTypes()) {
            return true;
        }
    }
    return false;
}

CPiiListFilterSort::CPiiListFilterSort() : filter_(FILTER_NONE), order_(ORDER_FAVORITES), player_(-1) {}

CPiiListFilterSort::~CPiiListFilterSort() {}

#pragma dont_inline on

void CPiiListFilterSort::Apply(std::tr1::shared_ptr<CUIList> list, Items& items, int player) {
    typedef Items::iterator Iterator;
    Sort(items, player);
    std::vector<std::tr1::shared_ptr<IUIListItem> >& shown = list->GetItems();
    shown.clear();
    switch (filter_) {
        default:
            for (Iterator it = items.begin(); it != items.end(); ++it) {
                shown.push_back(std::tr1::shared_ptr<IUIListItem>(*it));
            }
            break;
        case FILTER_TYPE: {
            u32 mask = 1 << type_;
            for (Iterator it = items.begin(); it != items.end(); ++it) {
                if (mask & (*it)->GetTypes()) {
                    shown.push_back(std::tr1::shared_ptr<IUIListItem>(*it));
                }
            }
            break;
        }
        case FILTER_ATTACK_TYPE: {
            u32 mask = 1 << type_;
            for (Iterator it = items.begin(); it != items.end(); ++it) {
                if (mask & (*it)->GetAttackTypes()) {
                    shown.push_back(std::tr1::shared_ptr<IUIListItem>(*it));
                }
            }
            break;
        }
        case FILTER_TITLE:
            for (Iterator it = items.begin(); it != items.end(); ++it) {
                if (title_ == (*it)->GetToy()->GetTitle()) {
                    shown.push_back(std::tr1::shared_ptr<IUIListItem>(*it));
                }
            }
            break;
        case FILTER_OWNER: {
            u32 owner = IGameSession::GetInstance()->GetOwnerInfo()->GetID();
            if (isOfOthers_ == 0) {
                for (Iterator it = items.begin(); it != items.end(); ++it) {
                    if (owner == (*it)->GetToy()->GetOwnerID()) {
                        shown.push_back(std::tr1::shared_ptr<IUIListItem>(*it));
                    }
                }
            } else {
                for (Iterator it = items.begin(); it != items.end(); ++it) {
                    if (owner != (*it)->GetToy()->GetOwnerID()) {
                        shown.push_back(std::tr1::shared_ptr<IUIListItem>(*it));
                    }
                }
            }
            break;
        }
    }
}

// Without this, the order of two instructions is not the same
#pragma c9x_alias_by_type on
void CPiiListFilterSort::Sort(Items& items, int player) {
    typedef bool (*Comparator)(const ItemPtr&, const ItemPtr&);
    Comparator comparators[ORDER_COUNT] = {SortFavorites, SortStrongest, SortWeakest, SortNewest,
                                           SortOldest,    SortNames,     SortSpecies};
    std::sort(items.begin(), items.end(), comparators[order_]);
    if (order_ == ORDER_FAVORITES && player >= 0 && items.size() != 0) {
        // The toy that the player uses is the first one
        CPlayer* owner = IGameSession::GetInstance()->GetPlayer(player);
        bool hasToy = owner->HasJoined() && owner->GetToyData();
        if (hasToy) {
            Items sorted;
            sorted.reserve(items.size());
            sorted.push_back(ItemPtr(0));
            for (Items::iterator it = items.begin(); it != items.end(); ++it) {
                if ((*it)->GetToy() == owner->GetToyData()) {
                    sorted[0] = *it;
                } else {
                    sorted.push_back(*it);
                }
            }
            if (sorted.size() == items.size()) {
                items.swap(sorted);
            }
        }
    }
}

#pragma c9x_alias_by_type reset
#pragma dont_inline reset

bool CPiiListFilterSort::RunMenus(std::tr1::shared_ptr<CUIManager> manager, int player, Items& items,
                                  Callback callback) {
    MenuOption options[3] = {{NULL, 0}, {NULL, 1}, {NULL, 2}};
    options[0].title = GetMessageOrEmpty(0x600A8);
    options[1].title = GetMessageOrEmpty(0x600A9);
    options[2].title = GetMessageOrEmpty(0x600AA);
    MenuParams params = {NULL, NULL, 3, 1, 3, 0, NULL, "menu"};
    params.title = GetMessageOrEmpty(0x600A7);
    params.options = options;
    params.paths = gCommonLayoutPaths;
    CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);
    PlaySE(SOUND_OPEN);

    while (true) {
        IController* input = IGameSession::GetInstance()->GetPlayer(player)->GetController();
        int choice = RunMenu(params, callbacks, input, manager, GetDefaultFonts(), true);
        switch (choice) {
            case 0:
                if (ChooseFilter(manager, player, items, callback)) {
                    return true;
                }
                params.selected = 0;
                break;
            case 1:
                if (ChooseOrder(manager, player, callback)) {
                    return true;
                }
                params.selected = 1;
                break;
            case 2:
                GetGameMap()->GetPauseMenu()->TakeScreenshot();
                return false;
            default:
                return false;
        }
        CFiber::Yield();
    }
}

bool HasTitle(const CPiiListFilterSort::Items& items) {
    const ItemPtr* first = &*items.begin();
    const ItemPtr* end = first + items.size();
    for (const ItemPtr* it = first; it != end; ++it) {
        if ((*it)->GetToy()->GetTitle() != 0) {
            return true;
        }
    }
    return false;
}

bool HasTitle(const CPiiListFilterSort::Items& items, int title) {
    const ItemPtr* first = &*items.begin();
    const ItemPtr* end = first + items.size();
    for (const ItemPtr* it = first; it != end; ++it) {
        if ((*it)->GetToy()->GetTitle() == title) {
            return true;
        }
    }
    return false;
}

bool HasSeveralOwners(const CPiiListFilterSort::Items& items) {
    u32 owner = IGameSession::GetInstance()->GetOwnerInfo()->GetID();
    const ItemPtr* end = &*items.begin() + items.size();
    const ItemPtr* it = &*items.begin();
    bool hasOwn = false;
    bool hasOther = false;
    for (; it != end; ++it) {
        if ((*it)->GetToy()->GetOwnerID() == owner) {
            hasOwn = true;
            if (hasOther) {
                return true;
            }
        } else {
            hasOther = true;
            if (hasOwn) {
                return true;
            }
        }
    }
    return false;
}

#pragma dont_inline on

bool CPiiListFilterSort::ChooseFilter(std::tr1::shared_ptr<CUIManager> manager, int player, Items& items,
                                      const Callback& callback) {
    MenuOption options[5] = {{NULL, 0}, {NULL, 1}, {NULL, 0}, {NULL, 0}, {NULL, 2}};
    options[0].title = GetMessageOrEmpty(0x600AC);
    options[1].title = GetMessageOrEmpty(0x600AD);
    options[2].title = GetMessageOrEmpty(0x600AE);
    options[2].value = HasTitle(items) ? 3 : -1;
    options[3].title = GetMessageOrEmpty(0x600AF);
    options[3].value = HasSeveralOwners(items) ? 4 : -1;
    options[4].title = GetMessageOrEmpty(0x600B0);
    MenuParams params = {NULL, NULL, 5, 1, 5, 0, NULL, "menu"};
    params.title = GetMessageOrEmpty(0x600AB);
    params.options = options;
    params.paths = gCommonLayoutPaths;
    switch (filter_) {
        default:
            params.selected = 2;
            break;
        case FILTER_TYPE:
            params.selected = 0;
            break;
        case FILTER_ATTACK_TYPE:
            params.selected = 1;
            break;
        case FILTER_TITLE:
            params.selected = 3;
            break;
        case FILTER_OWNER:
            params.selected = 4;
            break;
    }
    CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);

    while (true) {
        IController* input = IGameSession::GetInstance()->GetPlayer(player)->GetController();
        int choice = RunMenu(params, callbacks, input, manager, GetDefaultFonts(), true);
        switch (choice) {
            case 0:
                if (ChooseType(true, manager, player, items, callback)) {
                    return true;
                }
                params.selected = 0;
                break;
            case 1:
                if (ChooseType(false, manager, player, items, callback)) {
                    return true;
                }
                params.selected = 1;
                break;
            case 3:
                if (ChooseTitle(manager, player, items, callback)) {
                    return true;
                }
                params.selected = 3;
                break;
            case 4:
                if (ChooseOwner(manager, player, callback)) {
                    return true;
                }
                params.selected = 4;
                break;
            case 2:
                filter_ = FILTER_NONE;
                if (callback) {
                    callback(this);
                }
                return true;
            default:
                return false;
        }
        CFiber::Yield();
    }
}

#pragma dont_inline reset

bool CPiiListFilterSort::ChooseType(bool isOfToy, std::tr1::shared_ptr<CUIManager> manager, int player, Items& items,
                                    const Callback& callback) {
    // There is no text for the type 9
    MenuOption options[17] = {{NULL, 0},  {NULL, 1},  {NULL, 2},  {NULL, 3},  {NULL, 4},  {NULL, 5},
                              {NULL, 6},  {NULL, 7},  {NULL, 8},  {NULL, 10}, {NULL, 11}, {NULL, 12},
                              {NULL, 13}, {NULL, 14}, {NULL, 15}, {NULL, 16}, {NULL, 17}};
    options[0].title = GetMessageOrEmpty(0x40000);
    options[1].title = GetMessageOrEmpty(0x40001);
    options[2].title = GetMessageOrEmpty(0x40002);
    options[3].title = GetMessageOrEmpty(0x40003);
    options[4].title = GetMessageOrEmpty(0x40004);
    options[5].title = GetMessageOrEmpty(0x40005);
    options[6].title = GetMessageOrEmpty(0x40006);
    options[7].title = GetMessageOrEmpty(0x40007);
    options[8].title = GetMessageOrEmpty(0x40008);
    options[9].title = GetMessageOrEmpty(0x4000A);
    options[10].title = GetMessageOrEmpty(0x4000B);
    options[11].title = GetMessageOrEmpty(0x4000C);
    options[12].title = GetMessageOrEmpty(0x4000D);
    options[13].title = GetMessageOrEmpty(0x4000E);
    options[14].title = GetMessageOrEmpty(0x4000F);
    options[15].title = GetMessageOrEmpty(0x40010);
    options[16].title = GetMessageOrEmpty(0x40011);
    if (isOfToy) {
        for (int i = 0; i < 17; ++i) {
            if (!HasType(items, options[i].value)) {
                options[i].value = -1;
            }
        }
    } else {
        for (int i = 0; i < 17; ++i) {
            if (!HasAttackType(items, options[i].value)) {
                options[i].value = -1;
            }
        }
    }
    MenuParams params = {NULL, NULL, 17, 3, 6, 0, NULL, "menu"};
    params.title = GetMessageOrEmpty(isOfToy ? 0x600B1 : 0x600B2);
    params.options = options;
    bool isFiltered = filter_ == FILTER_TYPE || filter_ == FILTER_ATTACK_TYPE;
    params.selected = isFiltered ? type_ : -1;
    params.paths = gCommonLayoutPaths;
    CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);
    if (callback) {
        callbacks.select_.Add(std::tr1::bind(&CPiiListFilterSort::OnSelectType, this, std::tr1::placeholders::_1,
                                             isOfToy ? FILTER_TYPE : FILTER_ATTACK_TYPE, callback));
    }
    IController* input = IGameSession::GetInstance()->GetPlayer(player)->GetController();
    u32 choice = RunMenu(params, callbacks, input, manager, GetDefaultFonts(), true);
    if (choice <= 8 || (choice >= 10 && choice <= 17)) {
        filter_ = isOfToy ? FILTER_TYPE : FILTER_ATTACK_TYPE;
        type_ = choice;
        if (callback) {
            callback(this);
        }
        return true;
    }
    if (callback) {
        callback(this);
    }
    return false;
}

void CPiiListFilterSort::OnSelectType(BUI* menu, FilterType filter, const Callback& callback) {
    CUIMenu* list = dynamic_cast<CUIMenu*>(menu);
    if (list) {
        std::tr1::shared_ptr<IUIListItem> selected = list->GetSelectedItem();
        if (selected) {
            std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(selected);
            if (item) {
                FilterType oldFilter = filter_;
                int oldType = type_;
                filter_ = filter;
                type_ = item->GetValue();
                if (callback) {
                    callback(this);
                }
                filter_ = oldFilter;
                type_ = oldType;
            }
        }
    }
}

bool IsTextBefore(const wchar_t* const& a, const wchar_t* const& b) {
    return CompareText(a, b) < 0;
}

#pragma dont_inline on

bool CPiiListFilterSort::ChooseTitle(std::tr1::shared_ptr<CUIManager> manager, int player, Items& items,
                                     const Callback& callback) {
    std::vector<MenuOption> options;
    for (int title = 0; title < TITLE_COUNT; ++title) {
        if (HasTitle(items, title)) {
            MenuOption option;
            option.title = GetMessageOrEmpty(0x6001D + title);
            option.value = title;
            if (title == 0) {
                option.title = GetMessageOrEmpty(0x600B4);
            }
            options.push_back(option);
        }
    }
    std::sort(options.begin(), options.end(), IsTextBefore);
    int count = options.size();
    int columns = (count + 10) / 11;
    int rows = count < 11 ? count : 11;
    MenuParams params = {NULL, NULL, 0, 0, 0, 0, NULL, "menu"};
    params.title = GetMessageOrEmpty(0x600B3);
    params.options = &options[0];
    params.optionCount = options.size();
    params.columns = columns;
    params.rows = rows;
    params.selected = filter_ == FILTER_TITLE ? title_ : -1;
    params.paths = gCommonLayoutPaths;
    CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);
    if (callback) {
        callbacks.select_.Add(
            std::tr1::bind(&CPiiListFilterSort::OnSelectTitle, this, std::tr1::placeholders::_1, callback));
    }
    IController* input = IGameSession::GetInstance()->GetPlayer(player)->GetController();
    int choice = RunMenu(params, callbacks, input, manager, GetDefaultFonts(), true);
    if (0 <= choice && choice < TITLE_COUNT) {
        filter_ = FILTER_TITLE;
        title_ = choice;
        if (callback) {
            callback(this);
        }
        return true;
    }
    if (callback) {
        callback(this);
    }
    return false;
}

#pragma dont_inline reset

void CPiiListFilterSort::OnSelectTitle(BUI* menu, const Callback& callback) {
    CUIMenu* list = dynamic_cast<CUIMenu*>(menu);
    if (list) {
        std::tr1::shared_ptr<IUIListItem> selected = list->GetSelectedItem();
        if (selected) {
            std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(selected);
            if (item) {
                FilterType oldFilter = filter_;
                int oldTitle = title_;
                filter_ = FILTER_TITLE;
                title_ = item->GetValue();
                if (callback) {
                    callback(this);
                }
                filter_ = oldFilter;
                title_ = oldTitle;
            }
        }
    }
}

bool CPiiListFilterSort::ChooseOwner(std::tr1::shared_ptr<CUIManager> manager, int player, const Callback& callback) {
    MenuOption options[2] = {{NULL, 0}, {NULL, 1}};
    options[0].title = GetMessageOrEmpty(0x600B6);
    options[1].title = GetMessageOrEmpty(0x600B7);
    MenuParams params = {NULL, NULL, 2, 1, 2, 0, NULL, "menu"};
    params.title = GetMessageOrEmpty(0x600B5);
    params.options = options;
    params.selected = filter_ == FILTER_OWNER ? isOfOthers_ : -1;
    params.paths = gCommonLayoutPaths;
    CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);
    if (callback) {
        callbacks.select_.Add(
            std::tr1::bind(&CPiiListFilterSort::OnSelectOwner, this, std::tr1::placeholders::_1, callback));
    }
    IController* input = IGameSession::GetInstance()->GetPlayer(player)->GetController();
    u32 choice = RunMenu(params, callbacks, input, manager, GetDefaultFonts(), true);
    if (choice <= 1) {
        filter_ = FILTER_OWNER;
        isOfOthers_ = choice;
        if (callback) {
            callback(this);
        }
        return true;
    }
    if (callback) {
        callback(this);
    }
    return false;
}

void CPiiListFilterSort::OnSelectOwner(BUI* menu, const Callback& callback) {
    CUIMenu* list = dynamic_cast<CUIMenu*>(menu);
    if (list) {
        std::tr1::shared_ptr<IUIListItem> selected = list->GetSelectedItem();
        if (selected) {
            std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(selected);
            if (item) {
                FilterType oldFilter = filter_;
                int oldIsOfOthers = isOfOthers_;
                filter_ = FILTER_OWNER;
                isOfOthers_ = item->GetValue();
                if (callback) {
                    callback(this);
                }
                filter_ = oldFilter;
                isOfOthers_ = oldIsOfOthers;
            }
        }
    }
}

bool CPiiListFilterSort::ChooseOrder(std::tr1::shared_ptr<CUIManager> manager, int player, const Callback& callback) {
    MenuOption options[7] = {{NULL, 1}, {NULL, 2}, {NULL, 3}, {NULL, 4}, {NULL, 5}, {NULL, 6}, {NULL, 0}};
    options[0].title = GetMessageOrEmpty(0x600BA);
    options[1].title = GetMessageOrEmpty(0x600BB);
    options[2].title = GetMessageOrEmpty(0x600BC);
    options[3].title = GetMessageOrEmpty(0x600BD);
    options[4].title = GetMessageOrEmpty(0x600BE);
    options[5].title = GetMessageOrEmpty(0x600BF);
    options[6].title = GetMessageOrEmpty(0x600B9);
    MenuParams params = {NULL, NULL, 7, 1, 7, 0, NULL, "menu"};
    params.title = GetMessageOrEmpty(0x600B8);
    params.options = options;
    params.selected = order_;
    params.paths = gCommonLayoutPaths;
    CUIMenuSoundCallback callbacks(CUIMenuSoundCallback::MODE_ALL_SOUNDS);
    if (callback) {
        callbacks.select_.Add(
            std::tr1::bind(&CPiiListFilterSort::OnSelectOrder, this, std::tr1::placeholders::_1, callback));
    }
    IController* input = IGameSession::GetInstance()->GetPlayer(player)->GetController();
    u32 choice = RunMenu(params, callbacks, input, manager, GetDefaultFonts(), true);
    if (choice <= 6) {
        order_ = choice;
        if (callback) {
            callback(this);
        }
        return true;
    }
    if (callback) {
        callback(this);
    }
    return false;
}

void CPiiListFilterSort::OnSelectOrder(BUI* menu, const Callback& callback) {
    CUIMenu* list = dynamic_cast<CUIMenu*>(menu);
    if (list) {
        std::tr1::shared_ptr<IUIListItem> selected = list->GetSelectedItem();
        if (selected) {
            std::tr1::shared_ptr<CUIMenuItem> item = std::tr1::dynamic_pointer_cast<CUIMenuItem>(selected);
            if (item) {
                int oldOrder = order_;
                order_ = item->GetValue();
                if (callback) {
                    callback(this);
                }
                order_ = oldOrder;
            }
        }
    }
}
