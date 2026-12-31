#include "game/ui/IDlg.h"

#include <functional>
#include <memory>
#include <string>

#include "game/ui/IDlgPiiList.h"

#include <algorithm>
#include <list>
#include <vector>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/core/NResetMgr.h"
#include "game/core/Random.h"
#include "game/input/IController.h"
#include "game/io/CRemoteMemory.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"
#include "game/toys/CPiiPersonalData.h"

// Before CPlayer.h, which changes the options of the compiler
template std::tr1::shared_ptr<CPiiPersonalData>::shared_ptr(const std::tr1::shared_ptr<CPiiPersonalData>&);

#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPii.h"
#include "game/toys/CPiiBox.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/toys/CPiiListFilterSort.h"
#include "game/ui/CColorBtnTagProc.h"
#include "game/ui/CLayout.h"
#include "game/ui/CUIManager.h"
#include "game/ui/CUIPiiList.h"
#include "game/ui/CUIPiiListItem.h"
#include "game/ui/CUIPiiSpec.h"
#include "game/ui/CUIPlayerID.h"
#include "game/ui/HomeButton.h"
#include "game/ui/IDisconMsg.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/ui/IDlgPiiSelector.h"
#include "game/world/IGameMap.h"
#include "revolution/os.h"

enum {
    SOUND_ACCEPT = 9,
    SOUND_SELECT = 84,
    SOUND_CANCEL = 90,
};

enum { PLAYER_COUNT = 4 };

template <typename A> std::wstring FormatText(const wchar_t* format, const A& first) {
    NIntl::basic_formatter<wchar_t> formatter(format);
    return (formatter % first).str();
}

// What a button does. Empty when the controller of the player does not have the button.
std::wstring GetButtonHelp(int player, u32 button, int message) {
    IController* controller = IGameSession::GetInstance()->GetPlayer(player)->GetController();
    if (controller == NULL) {
        return L"";
    }
    const wchar_t* icon = controller->GetButtonIcon(button);
    if (icon == NULL || *icon == 0) {
        return L"";
    }
    return FormatText(GetMessageOrEmpty(message), icon) + L"\n";
}

// NULL when no player has the toy. The player `except` does not count.
CPlayer* FindPlayerWithToy(std::tr1::shared_ptr<CPiiPersonalData> toy, int except) {
    for (int i = 0; i < PLAYER_COUNT; i++) {
        if (i == except) {
            continue;
        }
        CPlayer* player = IGameSession::GetInstance()->GetPlayer(i);
        if (player->HasJoined() && (player->GetToyData() == toy || player->GetNextToyData() == toy)) {
            return player;
        }
    }
    return NULL;
}

namespace {

enum Kind {
    KIND_REMOTE = 1, // To choose the toys that go to the memory of the controller
    KIND_SELL = 2,
};

// What the player did in this frame
enum Event {
    EVENT_NONE = 0,
    EVENT_CLOSE = 1,
    EVENT_FILTER = 2,
    EVENT_FAVORITE = 3,
    // The reasons not to accept a toy. Those with a player have one value for each.
    EVENT_SELL_TOY_OF_PLAYER = 4,
    EVENT_SELL_FAVORITE = 8,
    EVENT_SELL_TOO_MANY = 9,
    EVENT_REMOTE_TOY_OF_PLAYER = 10,
    EVENT_REMOTE_FULL = 14,
    EVENT_BOX_FULL = 15,
    EVENT_REMOTE_TOO_MANY = 16,
    EVENT_HIGH_LEVEL = 17,
};

enum Change {
    CHANGE_NONE = 0,
    CHANGE_ADDED = 1,
    CHANGE_REMOVED = 2,
};

enum {
    BOX_CAPACITY = 1000,
    REMOTE_CAPACITY = 12,
    STACK_SIZE = 0x8000,
};

typedef std::vector<std::tr1::shared_ptr<CUIPiiListItem> > Items;
typedef std::list<std::tr1::shared_ptr<CPiiPersonalData> > Toys;

// For the order of the functions and of the data
typedef char ManagerSize[sizeof(std::tr1::shared_ptr<CUIManager>)];
typedef char ItemSize[sizeof(std::tr1::shared_ptr<CUIPiiListItem>)];

int sMinToyCount = 1;
int sRemoteCapacity = REMOTE_CAPACITY;

class CDlgPiiListImpl {
public:
    CDlgPiiListImpl(int player, int kind);

    void AddItems(const Toys& toys);
    void Load(bool background);
    void OnSelect(BUI* list);
    void OnAccept(BUI* list);
    void OnFilter(const CPiiListFilterSort* filter);
    void WriteRemote();
    void Sell();
    void Run();
    void RunList();
    void Finish();
    void ShowMessage(const wchar_t* text);
    bool Ask(const wchar_t* text);
    int CountInRemote();
    int CountInBox();
    int CountToKeep();
    int GetMinToyCount();

    int player_;
    int kind_;
    int event_;
    bool isMarking_;         // While the player holds the button, the next toys get the same mark
    bool isMarkingFavorite_; // The same for the other button
    Items items_;
    CPiiListFilterSort filter_;
    std::tr1::shared_ptr<CUIManager> manager_;
    std::tr1::shared_ptr<BUILayout> root_;
    std::tr1::shared_ptr<CUIPiiSpec> spec_;
    std::tr1::shared_ptr<CUIPiiList> list_;
    std::tr1::shared_ptr<CUIPlayerID> playerID_;
    std::tr1::shared_ptr<BUILayout> help_;
    std::tr1::shared_ptr<BUILayout> title_;
    std::tr1::shared_ptr<BUILayout> remoteMemory_;
    std::tr1::shared_ptr<BUILayout> saving_;
    std::tr1::shared_ptr<IDlgMsgWin> messageWindow_;
    CFiber fiber_;
    bool hasSelected_; // The first selection has no sound
};

#pragma dont_inline on

// The toys stay in the box until the first copy is in the controller, and the game is saved before the second one.
// Then a failure at any time does not lose a toy.
inline void CDlgPiiListImpl::WriteRemote() {
    NResetMgr::CDisable disableReset;
    CDisableHBM disableHomeButton;
    bool isChanged = false;
    for (Items::const_iterator it = items_.begin(); it != items_.end(); ++it) {
        if ((*it)->IsInRemote() != (*it)->GetToy()->IsInRemote()) {
            isChanged = true;
            break;
        }
    }
    if (!isChanged) {
        PlaySE(SOUND_CANCEL);
        return;
    }
    PlaySE(SOUND_ACCEPT);
    if (!Ask(GetMessageOrEmpty(0x60099))) {
        return;
    }
    CRemoteMemory* remote = IGameSession::GetInstance()->GetRemoteMemory(
        IGameSession::GetInstance()->GetPlayer(player_)->GetController()->GetChannel());
    remote->Update();
    remote->Wait(true);
    if (remote->TakeFatalError()) {
        ShowMessage(GetMessageOrEmpty(0x1000F));
        return;
    }
    if (remote->IsAborted() || remote->HasFailed()) {
        ShowMessage(GetMessageOrEmpty(0x6009E));
        GetGameMap()->GetDlgPiiSelector()->ShowEntrance();
        return;
    }
    std::tr1::shared_ptr<IDisconMsg::CDisable> disableDisconMsg(
        new IDisconMsg::CDisable(IGameSession::GetInstance()->GetDisconMsg()));
    remoteMemory_->GetLayout()->PlayMotion("begin");
    remoteMemory_->GetLayout()->EnqueueMotion("loop");
    remoteMemory_->GetLayout()->SetText("text", GetMessageOrEmpty(0x600EC, L"ここで Wiiリモコンに\nかきこみ"));
    remoteMemory_->GetLayout()->SetText("caution", GetMessageOrEmpty(0x600ED));
    saving_->GetLayout()->PlayMotion("begin");
    saving_->GetLayout()->EnqueueMotion("loop");

    // Each writing starts at another time
    OSTick start = OSGetTick();
    u32 delay = OSMillisecondsToTicks(Random::GetInt(0, 7000));
    while (OSGetTick() - start < delay) {
        CFiber::Yield();
    }

    Toys toBox;
    Toys toRemote;
    Items::iterator it;
    for (it = items_.begin(); it != items_.end(); ++it) {
        std::tr1::shared_ptr<CPiiPersonalData> toy = (*it)->GetToy();
        if ((*it)->IsInRemote() == toy->IsInRemote()) {
            continue;
        }
        if ((*it)->IsInRemote()) {
            remote->AddToy(toy);
            toRemote.push_back(toy);
        } else {
            remote->RemoveToy(toy);
            toBox.push_back(toy);
        }
    }
    CPiiCollectionBox* collection = IGameSession::GetInstance()->GetCollectionBox();
    collection->KeepCopy();
    for (Toys::iterator it = toBox.begin(); it != toBox.end(); ++it) {
        std::tr1::shared_ptr<CPiiPersonalData> toy = *it;
        IGameSession::GetInstance()->GetTeamBox()->AddToy(toy);
        int species = toy->GetSpeciesData()->GetSpecies();
        int form = toy->GetSpeciesData()->GetForm();
        bool isRare = toy->HasRareColor();
        collection->Record(species, form, CPiiCollectionBox::STATE_OWNED, isRare);
    }
    for (Toys::iterator it = toRemote.begin(); it != toRemote.end(); ++it) {
        IGameSession::GetInstance()->GetTeamBox()->RemoveToy(*it);
    }
    IGameSession::GetInstance()->StartFadeIn();
    remote->Write(1);
    while (!IGameSession::GetInstance()->IsMapChangeFinished()) {
        CFiber::Yield();
    }
    remote->Wait(true);
    bool hasConnectionChanged = remote->HasConnectionChanged();
    remote->HasFailed();
    bool hasFailed = false;
    if (remote->HasFailed() || hasConnectionChanged) {
        hasFailed = true;
    }
    bool isSaved = false;
    if (!hasFailed) {
        // The order of the last two steps changes, so nobody can learn when to remove the battery
        if (Random::GetChance(0.5f)) {
            remote->Write(2);
            remote->Wait(true);
            hasFailed = remote->HasFailed();
            if (!hasFailed) {
                IGameSession::GetInstance()->UpdateFade();
                while (!IGameSession::GetInstance()->IsMapChangeFinished()) {
                    CFiber::Yield();
                }
            }
        } else {
            IGameSession::GetInstance()->UpdateFade();
            while (!IGameSession::GetInstance()->IsMapChangeFinished()) {
                CFiber::Yield();
            }
            remote->Write(2);
            remote->Wait(true);
            hasFailed = remote->HasFailed();
            isSaved = hasFailed;
        }
    }
    if (hasFailed) {
        CPiiBox* box = remote->GetBox();
        for (Toys::iterator it = toBox.begin(); it != toBox.end(); ++it) {
            box->RemoveToy(*it);
            box->AddToy(*it);
            remote->AddToy(*it);
        }
        for (Toys::iterator it = toRemote.begin(); it != toRemote.end(); ++it) {
            remote->RemoveToy(*it);
        }
        IGameSession::GetInstance()->GetCollectionBox()->RestoreCopy();
        for (Toys::iterator it = toBox.begin(); it != toBox.end(); ++it) {
            IGameSession::GetInstance()->GetTeamBox()->RemoveToy(*it);
        }
        for (Toys::iterator it = toRemote.begin(); it != toRemote.end(); ++it) {
            IGameSession::GetInstance()->GetTeamBox()->AddToy(*it);
        }
        if (isSaved) {
            IGameSession::GetInstance()->StartFadeOut();
            while (!IGameSession::GetInstance()->IsMapChangeFinished()) {
                CFiber::Yield();
            }
        }
    }

    while (OSGetTick() - start < OSSecondsToTicks(10)) {
        CFiber::Yield();
    }
    CLayout::MotionPtr end = saving_->GetLayout()->PlayMotionNext("end");
    end->WaitStart();
    remoteMemory_->GetLayout()->PlayMotion("end")->Wait();
    end->Wait();
    disableDisconMsg.reset();
    if (remote->HasFailed() || hasConnectionChanged) {
        if (remote->TakeFatalError()) {
            ShowMessage(GetMessageOrEmpty(0x1000F));
        } else {
            ShowMessage(GetMessageOrEmpty(0x6009C));
        }
    }
    remote->GetBox();
}

#pragma dont_inline reset

inline CDlgPiiListImpl::CDlgPiiListImpl(int player, int kind)
    : player_(player), kind_(kind), event_(EVENT_NONE), isMarking_(false), isMarkingFavorite_(false),
      manager_(new CUIManager), root_(new BUILayout), spec_(new CUIPiiSpec), list_(new CUIPiiList),
      playerID_(new CUIPlayerID), help_(new BUILayout), title_(new BUILayout), remoteMemory_(new BUILayout),
      saving_(new BUILayout), hasSelected_(false) {
    items_.clear();
    AddItems(IGameSession::GetInstance()->GetTeamBox()->GetToys());
    if (kind_ == KIND_REMOTE) {
        CPlayer* owner = IGameSession::GetInstance()->GetPlayer(player_);
        if (owner->HasJoined()) {
            IController* controller = owner->GetController();
            if (controller != NULL && controller->IsConnected() &&
                controller->GetType() == IController::TYPE_WII_REMOTE) {
                AddItems(
                    IGameSession::GetInstance()->GetRemoteMemory(controller->GetChannel())->GetBox()->GetToys());
            }
        }
    }
    Load(false);
    fiber_.Start(std::tr1::bind(&CDlgPiiListImpl::Run, this), STACK_SIZE);
}

inline void CDlgPiiListImpl::ShowMessage(const wchar_t* text) {
    if (!messageWindow_) {
        messageWindow_ = IDlgMsgWin::Create(false, true);
        messageWindow_->SetPlayer(player_);
    }
    messageWindow_->ShowMessage(text);
    messageWindow_->WaitClosed();
}

inline bool CDlgPiiListImpl::Ask(const wchar_t* text) {
    if (!messageWindow_) {
        messageWindow_ = IDlgMsgWin::Create(false, true);
        messageWindow_->SetPlayer(player_);
    }
    bool isYes = messageWindow_->Ask(text);
    messageWindow_->WaitClosed();
    return isYes;
}

inline void CDlgPiiListImpl::AddItems(const Toys& toys) {
    for (Toys::const_iterator it = toys.begin(); it != toys.end(); ++it) {
        std::tr1::shared_ptr<CUIPiiListItem> item(
            new CUIPiiListItem(std::tr1::shared_ptr<CPiiPersonalData>(*it), player_));
        items_.push_back(item);
    }
}

inline void CDlgPiiListImpl::OnSelect(BUI*) {
    if (!hasSelected_) {
        hasSelected_ = true;
    } else {
        PlaySE(SOUND_SELECT);
    }
    std::tr1::shared_ptr<IUIListItem> selected = list_->GetSelectedItem();
    if (!selected) {
        return;
    }
    std::tr1::shared_ptr<CUIPiiListItem> item = std::tr1::static_pointer_cast<CUIPiiListItem>(selected);
    if (item->GetToy()->IsAbilityHidden()) {
        item->GetToy()->SetNewlyShown(true);
        item->GetToy()->SetAbilityHidden(false);
        list_->Update();
    }
    IController* controller = IGameSession::GetInstance()->GetPlayer(player_)->GetController();
    if (controller != NULL && (controller->GetHeld() & BUTTON_MINUS) && !(controller->GetPressed() & BUTTON_MINUS)) {
        if (item->GetToy()->IsFavorite()) {
            if (!isMarkingFavorite_) {
                item->GetToy()->SetFavorite(false);
                PlaySE(SOUND_CANCEL);
            }
        } else if (isMarkingFavorite_) {
            item->GetToy()->SetFavorite(true);
            PlaySE(SOUND_ACCEPT);
        }
    }
    spec_->SetToy(item->GetToy(), player_);
}

inline int CDlgPiiListImpl::CountInRemote() {
    int count = 0;
    for (Items::const_iterator it = items_.begin(); it != items_.end(); ++it) {
        if ((*it)->IsInRemote()) {
            count++;
        }
    }
    return count;
}

inline int CDlgPiiListImpl::CountInBox() {
    int count = 0;
    if (false) { // Only for the order of the functions in the file
        Items::const_iterator* it = NULL;
        **it;
        ++*it;
    }
    for (Items::const_iterator it = items_.begin(); it != items_.end(); ++it) {
        if (!(*it)->IsInRemote()) {
            count++;
        }
    }
    return count;
}

inline int CDlgPiiListImpl::CountToKeep() {
    int count = 0;
    for (Items::const_iterator it = items_.begin(); it != items_.end(); ++it) {
        if (!(*it)->IsMarkedToSell()) {
            count++;
        }
    }
    return count;
}

// Each player needs one toy
inline int CDlgPiiListImpl::GetMinToyCount() {
    int count = 0;
    for (int i = 0; i < PLAYER_COUNT; i++) {
        if (IGameSession::GetInstance()->GetPlayer(i)->HasJoined()) {
            count++;
        }
    }
    return std::max(count, sMinToyCount);
}

inline void CDlgPiiListImpl::OnAccept(BUI*) {
    IController* controller = IGameSession::GetInstance()->GetPlayer(player_)->GetController();
    bool isPressed = false;
    if (controller != NULL && (controller->GetPressed() & BUTTON_2)) {
        isPressed = true;
    }
    if (isPressed) {
        isMarking_ = false;
    }
    std::tr1::shared_ptr<IUIListItem> selected = list_->GetSelectedItem();
    if (selected) {
        std::tr1::shared_ptr<CUIPiiListItem> item = std::tr1::static_pointer_cast<CUIPiiListItem>(selected);
        int change = CHANGE_NONE;
        switch (kind_) {
            case KIND_REMOTE:
                if (IGameSession::GetInstance()->GetOwnerInfo()->GetID() != item->GetToy()->GetOwnerID() &&
                    item->GetToy()->GetLimitedLevel() < item->GetToy()->GetLevel()) {
                    event_ = EVENT_HIGH_LEVEL;
                    break;
                }
                if ((isPressed && item->IsInRemote()) || (!isPressed && !isMarking_)) {
                    if (CountInBox() < BOX_CAPACITY) {
                        change = CHANGE_NONE;
                        if (item->IsInRemote()) {
                            change = CHANGE_REMOVED;
                        }
                        item->SetInRemote(false);
                    } else {
                        event_ = EVENT_BOX_FULL;
                    }
                } else {
                    CPlayer* owner;
                    owner = FindPlayerWithToy(item->GetToy(), player_);
                    if (owner != NULL) {
                        event_ = owner->GetIndex() + EVENT_REMOTE_TOY_OF_PLAYER;
                        break;
                    }
                    if (CountInRemote() + 1 > REMOTE_CAPACITY) {
                        event_ = EVENT_REMOTE_FULL;
                        break;
                    }
                    if (CountInBox() <= GetMinToyCount() && !item->IsInRemote()) {
                        event_ = EVENT_REMOTE_TOO_MANY;
                        break;
                    }
                    change = item->IsInRemote() ^ 1;
                    item->SetInRemote(true);
                    if (isPressed) {
                        isMarking_ = true;
                    }
                }
                break;
            case KIND_SELL:
                if (item->GetToy()->IsFavorite()) {
                    event_ = EVENT_SELL_FAVORITE;
                    break;
                }
                if ((isPressed && item->IsMarkedToSell()) || (!isPressed && !isMarking_)) {
                    change = CHANGE_NONE;
                    if (item->IsMarkedToSell()) {
                        change = CHANGE_REMOVED;
                    }
                    item->SetMarkedToSell(false);
                } else {
                    CPlayer* owner;
                    owner = FindPlayerWithToy(item->GetToy(), -1);
                    if (owner != NULL) {
                        event_ = owner->GetIndex() + EVENT_SELL_TOY_OF_PLAYER;
                        break;
                    }
                    if (CountToKeep() <= GetMinToyCount() && !item->IsMarkedToSell()) {
                        event_ = EVENT_SELL_TOO_MANY;
                        break;
                    }
                    change = item->IsMarkedToSell() ^ 1;
                    item->SetMarkedToSell(true);
                    if (isPressed) {
                        isMarking_ = true;
                    }
                }
                break;
        }
        switch (change) {
            case CHANGE_REMOVED:
                PlaySE(SOUND_CANCEL);
                break;
            case CHANGE_ADDED:
                PlaySE(SOUND_ACCEPT);
                break;
        }
    }
}

inline void CDlgPiiListImpl::OnFilter(const CPiiListFilterSort* filter) {
    const_cast<CPiiListFilterSort*>(filter)->Apply(list_, items_, player_);
    list_->Select(0);
}

inline void CDlgPiiListImpl::Run() {
    CFiber::YieldReady();
    if (kind_ == KIND_REMOTE) {
        IController* controller = IGameSession::GetInstance()->GetPlayer(player_)->GetController();
        if (controller == NULL || !controller->IsConnected() ||
            controller->GetType() != IController::TYPE_WII_REMOTE) {
            ShowMessage(GetMessageOrEmpty(0x6008F));
            CFiber::Yield();
            return;
        }
        CRemoteMemory* remote = IGameSession::GetInstance()->GetRemoteMemory(controller->GetChannel());
        remote->Wait(true);
        if (remote->TakeFatalError()) {
            ShowMessage(GetMessageOrEmpty(0x1000F));
            return;
        }
        remote->Update();
        remote->Wait(true);
        if (remote->TakeFatalError()) {
            ShowMessage(GetMessageOrEmpty(0x1000F));
            return;
        }
        if (remote->IsAborted() || remote->HasFailed()) {
            ShowMessage(GetMessageOrEmpty(0x6009E));
            GetGameMap()->GetDlgPiiSelector()->ShowEntrance();
            return;
        }
        if (remote->IsOfOtherGame()) {
            if (!Ask(GetMessageOrEmpty(0x6009A))) {
                return;
            }
        }
        if (remote->IsLocked()) {
            ShowMessage(GetMessageOrEmpty(0x6009B));
        }
    }
    RunList();
}

inline void CDlgPiiListImpl::Finish() {
    switch (kind_) {
        case KIND_REMOTE:
            WriteRemote();
            break;
        case KIND_SELL:
            Sell();
            break;
    }
}

inline void CDlgPiiListImpl::RunList() {
    filter_.Apply(list_, items_, player_);
    list_->Select(0);
    root_->GetLayout()->PlayMotion("begin")->Wait();
    event_ = EVENT_NONE;
    while (true) {
        IController* controller = IGameSession::GetInstance()->GetPlayer(player_)->GetController();
        if (controller == NULL) {
            event_ = EVENT_CLOSE;
        } else if (controller->GetPressed() & BUTTON_1) {
            event_ = EVENT_CLOSE;
        } else if (controller->GetPressed() & BUTTON_PLUS) {
            event_ = EVENT_FILTER;
        } else if (controller->GetPressed() & BUTTON_MINUS) {
            event_ = EVENT_FAVORITE;
        } else {
            manager_->SendInput(controller);
        }
        int event = event_;
        event_ = EVENT_NONE;
        switch (event) {
            case EVENT_FILTER:
                CFiber::Yield();
                filter_.RunMenus(manager_, player_, items_,
                                 std::tr1::bind(&CDlgPiiListImpl::OnFilter, this, std::tr1::placeholders::_1));
                break;
            case EVENT_FAVORITE: {
                std::tr1::shared_ptr<IUIListItem> selected = list_->GetSelectedItem();
                if (selected) {
                    std::tr1::shared_ptr<CUIPiiListItem> item =
                        std::tr1::static_pointer_cast<CUIPiiListItem>(selected);
                    bool isFavorite = !item->GetToy()->IsFavorite();
                    item->GetToy()->SetFavorite(isFavorite);
                    if (isFavorite) {
                        PlaySE(SOUND_ACCEPT);
                    } else {
                        PlaySE(SOUND_CANCEL);
                    }
                    isMarkingFavorite_ = isFavorite;
                }
                break;
            }
            case EVENT_SELL_TOY_OF_PLAYER:
            case EVENT_SELL_TOY_OF_PLAYER + 1:
            case EVENT_SELL_TOY_OF_PLAYER + 2:
            case EVENT_SELL_TOY_OF_PLAYER + 3:
                CFiber::Yield();
                ShowMessage(FormatText(GetMessageOrEmpty(0x60090), GetMessageOrEmpty(0x1003E + event)).c_str());
                break;
            case EVENT_SELL_FAVORITE:
                CFiber::Yield();
                ShowMessage(GetMessageOrEmpty(0x60091));
                break;
            case EVENT_SELL_TOO_MANY: {
                CFiber::Yield();
                NIntl::basic_formatter<wchar_t> formatter(GetMessageOrEmpty(0x60092));
                formatter.SetNextFormat(L"%d") % GetMinToyCount();
                ShowMessage(formatter.c_str());
                break;
            }
            case EVENT_REMOTE_TOY_OF_PLAYER:
            case EVENT_REMOTE_TOY_OF_PLAYER + 1:
            case EVENT_REMOTE_TOY_OF_PLAYER + 2:
            case EVENT_REMOTE_TOY_OF_PLAYER + 3:
                CFiber::Yield();
                ShowMessage(FormatText(GetMessageOrEmpty(0x60093), GetMessageOrEmpty(0x10038 + event)).c_str());
                break;
            case EVENT_REMOTE_FULL: {
                CFiber::Yield();
                NIntl::basic_formatter<wchar_t> formatter(GetMessageOrEmpty(0x60094));
                formatter.SetNextFormat(L"%d") % sRemoteCapacity;
                ShowMessage(formatter.c_str());
                break;
            }
            case EVENT_BOX_FULL:
                CFiber::Yield();
                ShowMessage(GetMessageOrEmpty(0x60095));
                break;
            case EVENT_REMOTE_TOO_MANY: {
                CFiber::Yield();
                NIntl::basic_formatter<wchar_t> formatter(GetMessageOrEmpty(0x60096));
                formatter.SetNextFormat(L"%d") % GetMinToyCount();
                ShowMessage(formatter.c_str());
                break;
            }
            case EVENT_HIGH_LEVEL:
                CFiber::Yield();
                ShowMessage(GetMessageOrEmpty(0x60097));
                break;
            case EVENT_CLOSE:
                goto finished;
        }
        CFiber::Yield();
    }
finished:
    CFiber::Yield();
    root_->GetLayout()->PlayMotion("end")->Wait();
    Finish();
}

inline void CDlgPiiListImpl::Load(bool background) {
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    const char* const* paths = gCommonLayoutPaths;
    root_->Load(paths, "dlgpiilist_root", fonts, background);
    spec_->Load(paths, "piispec2", fonts, background);
    list_->Load(paths, "dlgpiilist_list", fonts, background);
    playerID_->Setup(player_, CUIPlayerID::MODE_NUMBER, paths, "playerid", fonts, background);
    help_->Load(paths, "dlgpiilist_help", fonts, background);
    title_->Load(paths, "dlgpiilist_title", fonts, background);
    remoteMemory_->Load(paths, "remote_memory", fonts, background);
    remoteMemory_->GetLayout()->PlayMotion("init");
    saving_->Load(paths, "saving", fonts, background);
    manager_->AddChild(root_);
    root_->AttachChild("PIISPEC", spec_);
    root_->AttachChild("LIST", list_);
    root_->AttachChild("PLAYERID", playerID_);
    root_->AttachChild("HELP", help_);
    root_->AttachChild("TITLE", title_);
    root_->AddChild(remoteMemory_);
    root_->AddChild(saving_);
    list_->SetScrollRange(2, list_->GetLineCount() - 2);
    list_->GetSelectCallbacks().Add(std::tr1::bind(&CDlgPiiListImpl::OnSelect, this, std::tr1::placeholders::_1));
    list_->GetAcceptCallbacks().Add(std::tr1::bind(&CDlgPiiListImpl::OnAccept, this, std::tr1::placeholders::_1));
    list_->SetScrollMode(CUIList::SCROLL_PAGES);
    list_->SetChangesPage(true);
    list_->SetAcceptsWhileHeld(true);
    playerID_->Update();
    switch (kind_) {
        case KIND_REMOTE:
            title_->GetLayout()->SetText("TITLE", GetMessageOrEmpty(0x6008D));
            CColorBtnTagProc::Attach(help_->GetLayout()->SetText(
                "HELP", (GetButtonHelp(player_, BUTTON_LEFT, 0x600A4) +
                         GetButtonHelp(player_, BUTTON_2, 0x600A1) +
                         GetButtonHelp(player_, BUTTON_1, 0x6009F) +
                         GetButtonHelp(player_, BUTTON_PLUS, 0x600A6) +
                         GetButtonHelp(player_, BUTTON_MINUS, 0x600A5))
                            .c_str()));
            break;
        case KIND_SELL:
            title_->GetLayout()->SetText("TITLE", GetMessageOrEmpty(0x6008E));
            CColorBtnTagProc::Attach(help_->GetLayout()->SetText(
                "HELP", (GetButtonHelp(player_, BUTTON_LEFT, 0x600A4) +
                         GetButtonHelp(player_, BUTTON_2, 0x600A3) +
                         GetButtonHelp(player_, BUTTON_1, 0x6009F) +
                         GetButtonHelp(player_, BUTTON_PLUS, 0x600A6) +
                         GetButtonHelp(player_, BUTTON_MINUS, 0x600A5))
                            .c_str()));
            break;
    }
    manager_->SetFocus(list_.get());
}

inline std::tr1::shared_ptr<BUI::Callback> BUI::CallbackList::Add(const Callback& callback) {
    if (callback) {
        std::tr1::shared_ptr<Callback> copy(new Callback(callback));
        if (callbacks_ == NULL) {
            callbacks_ = new List;
        }
        callbacks_->push_back(copy);
        return copy;
    }
    return std::tr1::shared_ptr<Callback>();
}

// A script calculates the money
inline void CDlgPiiListImpl::Sell() {
    Toys toys;
    for (Items::const_iterator it = items_.begin(); it != items_.end(); ++it) {
        if ((*it)->IsMarkedToSell()) {
            toys.push_back((*it)->GetToy());
        }
    }
    if (toys.empty()) {
        PlaySE(SOUND_CANCEL);
        return;
    }
    PlaySE(SOUND_ACCEPT);
    if (!Ask(GetMessageOrEmpty(0x60098))) {
        return;
    }
    for (Toys::iterator it = toys.begin(); it != toys.end(); ++it) {
        (*it)->SetSelling(true);
    }
    std::tr1::shared_ptr<CPpuEngine> engine(new CPpuEngine);
    engine->Execute("ToyBoxRecipe.pkc", 1, IGameSession::GetInstance()->GetEnvironment());
    for (Toys::iterator it = toys.begin(); it != toys.end(); ++it) {
        (*it)->SetSelling(false);
        IGameSession::GetInstance()->GetTeamBox()->RemoveToy(*it);
    }
}

class CDlgPiiList : public IDlgPiiList, public std::tr1::enable_shared_from_this<CDlgPiiList> {
public:
    CDlgPiiList() {}

    virtual bool CanClose() { return false; }
    virtual bool Close() {
        if (impl_) {
            impl_->event_ = EVENT_CLOSE;
        }
        GetGameMap()->RemoveDialog(shared_from_this());
        return true;
    }

    virtual int GetKind() {
        if (impl_) {
            return impl_->kind_;
        }
        return 0;
    }
    virtual bool Show(int player, int kind);

    virtual void Calc() {
        if (impl_) {
            CDlgPiiListImpl* impl = impl_.get();
            impl->list_->Update();
            impl->manager_->Calc();
            if (impl->messageWindow_) {
                impl->messageWindow_->Calc();
            }
            impl->fiber_.Resume();
            if (impl_->fiber_.IsFinished()) {
                impl_.reset();
                GetGameMap()->RemoveDialog(shared_from_this());
            }
        }
    }
    virtual void CalcMtx() {
        if (impl_) {
            CDlgPiiListImpl* impl = impl_.get();
            impl->manager_->CalcMtx();
            if (impl->messageWindow_) {
                impl->messageWindow_->CalcMtx();
            }
        }
    }
    virtual void CalcView() {
        if (impl_) {
            CDlgPiiListImpl* impl = impl_.get();
            impl->manager_->CalcView();
            if (impl->messageWindow_) {
                impl->messageWindow_->CalcView();
            }
        }
    }
    virtual void Draw() {
        if (impl_) {
            CDlgPiiListImpl* impl = impl_.get();
            impl->manager_->Draw();
            if (impl->messageWindow_) {
                impl->messageWindow_->Draw();
            }
        }
    }

private:
    std::tr1::shared_ptr<CDlgPiiListImpl> impl_;
};

} // namespace

std::tr1::shared_ptr<IDlgPiiList> IDlgPiiList::Create(bool) {
    return std::tr1::shared_ptr<CDlgPiiList>(new CDlgPiiList);
}

namespace {

inline bool CDlgPiiList::Show(int player, int kind) {
    if (impl_) {
        if (impl_->kind_ != kind) {
            Close();
            return false;
        }
        return true;
    }
    if (!GetGameMap()->AddDialog(shared_from_this())) {
        return false;
    }
    GetGameMap()->SetPaused(true);
    CDlgPiiListImpl* impl = new CDlgPiiListImpl(player, kind);
    impl_.reset(impl);
    return true;
}

} // namespace
