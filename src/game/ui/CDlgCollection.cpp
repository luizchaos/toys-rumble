#include "game/ui/IDlg.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/world/IGameMap.h"
#include "game/ui/IDlgCollection.h"

#include <algorithm>
#include <set>
#include <vector>

// The compiler writes the functions of the templates in the opposite order of their first use
enum { FIRST_TEMPLATE = sizeof(std::vector<u16>) };

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/core/Math.h"
#include "game/input/IController.h"
#include "game/io/SaveData.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/CPiiTex.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/CLayout.h"
#include "game/ui/CUIList.h"
#include "game/ui/CUIManager.h"

namespace {

enum {
    SOUND_SCROLL = 22,
    SOUND_COMPLETE = 23,
    SOUND_CLOSE = 90,
};

enum {
    FLAG_COMPLETE_SHOWN = 18,
};

// See CPiiCollectionBox::GetState
enum SpeciesState {
    STATE_DEFEATED = 2,
    STATE_TAKEN = 3,
};

enum { SECRET_SPECIES = 151 }; // The list has it only after the player takes it

u16 sSecretSpecies = SECRET_SPECIES;

inline u32 GetFormBit(u32 forms, u8 form) {
    return forms & (1 << form);
}

// The cells of the line that the list shows, one for each species
class CDlgCollectionItemModel {
public:
    struct Model {
        Model() {}

        CLayout layout_;
        bool isReady_;
        u16 species_;
        std::tr1::shared_ptr<CPiiTex> picture_;
    };

    CDlgCollectionItemModel() : isAttached_(false), frame_(0) {}

    void Load(bool background) {
        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        const char* const* paths = gCommonLayoutPaths;
        CLayout line;
        line.Load(paths, "collection_list_item", fonts, background);
        u32 count = 0;
        while (line.FindPane(FormatString("MODEL%d", count).c_str())) {
            count++;
        }
        models_.resize(count);
        for (u32 i = 0; i < count; i++) {
            std::tr1::shared_ptr<Model> model(new Model);
            models_[i] = model;
            model->layout_.Load(paths, "collection_list_item_model", fonts, background);
            model->layout_.SetVisible(false);
            model->isReady_ = true;
        }
    }

    u32 GetCount() const { return models_.size(); }

    // Prepares one cell in each frame
    void Calc(void*& cell, u32& normalBit, u32& rareBit) {
        bool canPrepare = true;
        CPiiCollectionBox* box = IGameSession::GetInstance()->GetCollectionBox();
        for (u32 i = 0; i < models_.size(); i++) {
            cell = models_[i].get();
            if (canPrepare && !static_cast<Model*>(cell)->isReady_) {
                bool isEven = !(i & 1);
                u16 species = static_cast<Model*>(cell)->species_;
                int state = box->GetState(species);
                bool isUnknown = false;
                if (state != STATE_TAKEN && state != STATE_DEFEATED) {
                    isUnknown = true;
                }
                static_cast<Model*>(cell)->layout_.SetVisible("UNKNOWN", isUnknown);
                static_cast<Model*>(cell)->layout_.SetVisible("DEFEATED", state == STATE_DEFEATED);
                static_cast<Model*>(cell)->layout_.SetVisible("GOT", state == STATE_TAKEN);
                static_cast<Model*>(cell)->layout_.SetVisible("RARE", false);
                static_cast<Model*>(cell)->layout_.SetVisible("NAME", !isUnknown);
                static_cast<Model*>(cell)->layout_.SetVisible("EVEN_BK", isEven);
                static_cast<Model*>(cell)->layout_.SetVisible("ODD_BK", !isEven);
                int normalRank = box->GetBestRank(species, 0);
                static_cast<Model*>(cell)->layout_.SetVisible("N_SILVER", normalRank == 2);
                static_cast<Model*>(cell)->layout_.SetVisible("N_GOLD", normalRank == 3);
                static_cast<Model*>(cell)->layout_.SetVisible("N_BRONZE", normalRank == 1);
                int hardRank = box->GetBestRank(species, 1);
                static_cast<Model*>(cell)->layout_.SetVisible("H_SILVER", hardRank == 2);
                static_cast<Model*>(cell)->layout_.SetVisible("H_GOLD", hardRank == 3);
                static_cast<Model*>(cell)->layout_.SetVisible("H_BRONZE", hardRank == 1);
                int extraRank = box->GetBestRank(species, 2);
                static_cast<Model*>(cell)->layout_.SetVisible("E_SILVER", extraRank == 2);
                static_cast<Model*>(cell)->layout_.SetVisible("E_GOLD", extraRank == 3);
                static_cast<Model*>(cell)->layout_.SetVisible("E_BRONZE", extraRank == 1);

                if (state == STATE_TAKEN) {
                    bool isRare = false;
                    u32 rareForms = box->GetRareForms(species);
                    u32 normalForms = box->GetForms(species);
                    if (normalForms == 0 && rareForms == 0) {
                        normalForms = 1;
                    }
                    models_[i]->picture_.reset(new CPiiTex(256, 256));
                    models_[i]->layout_.SetTexture("GOT_TEX", models_[i]->picture_->GetTexMap(), -1);
                    for (u8 form = 0; form < 32; form++) {
                        if (!IsValidForm(species, form)) {
                            break;
                        }
                        const PiiSpeciesData* data = GetSpeciesData(species, form);
                        normalBit = static_cast<u32>(GetFormBit(normalForms, form));
                        rareBit = static_cast<u32>(GetFormBit(rareForms, form));
                        for (int color = 0; color <= 1; color++) {
                            if (color == 0) {
                                if (normalBit == 0) {
                                    continue;
                                }
                            } else {
                                if (rareBit == 0) {
                                    continue;
                                }
                                isRare = true;
                            }
                            std::tr1::shared_ptr<CPiiPersonalData> toy = CreateToy(
                                IGameSession::GetInstance()->GetOwnerInfo(), data, data->GetDefaultSex());
                            if (color != 0) {
                                toy->SetRareColor();
                            } else {
                                toy->SetNormalColor();
                            }
                            u32 index = models_[i]->picture_->Add(toy);
                            if (index != 0) {
                                models_[i]->picture_->SetVisible(index, false);
                            }
                        }
                    }
                    static_cast<Model*>(cell)->layout_.SetVisible("RARE", isRare);
                } else if (state == STATE_DEFEATED) {
                    const PiiSpeciesData* data = GetSpeciesData(species, 0);
                    std::tr1::shared_ptr<CPiiPersonalData> toy =
                        CreateToy(IGameSession::GetInstance()->GetOwnerInfo(), data, data->GetDefaultSex());
                    toy->SetNormalColor();
                    models_[i]->picture_.reset(new CPiiTex(toy, 256, 256));
                    models_[i]->layout_.SetTexture("DEFEATED_TEX", models_[i]->picture_->GetTexMap(), -1);
                }

                static_cast<Model*>(cell)->layout_.SetText("NAME", GetSpeciesData(species, 0)->GetName());
                static_cast<Model*>(cell)->layout_.SetVisible(true);
                models_[i]->isReady_ = true;
                canPrepare = false;
            }

            // The forms and the colors take turns
            CPiiTex* picture = models_[i]->picture_.get();
            if (models_[i]->picture_) {
                if (frame_ == 0 && picture->GetCount() >= 2) {
                    u32 current = 0;
                    while (current < picture->GetCount()) {
                        if (picture->IsVisible(current)) {
                            picture->SetVisible(current, false);
                            break;
                        }
                        current++;
                    }
                    models_[i]->picture_->SetVisible((current + 1) % picture->GetCount(), true);
                }
                models_[i]->picture_->Calc();
            }
            static_cast<Model*>(cell)->layout_.Calc();
        }
        frame_ = (frame_ + 1) % 60;
    }

    void CalcMtx() {
        for (u32 i = 0; i < models_.size(); i++) {
            if (models_[i]->picture_) {
                models_[i]->picture_->CalcMtx();
            }
        }
    }

    void CalcView() {
        for (u32 i = 0; i < models_.size(); i++) {
            if (models_[i]->picture_) {
                models_[i]->picture_->CalcView();
            }
        }
    }

    void Draw() {
        for (u32 i = 0; i < models_.size(); i++) {
            models_[i]->layout_.Draw();
        }
    }

private:
    bool isAttached_;

public:
    std::vector<std::tr1::shared_ptr<Model> > models_;
    int frame_;

    // Here, after the members, for the place of the virtual table
    virtual void Update(CLayout* layout, const std::vector<u16>& species) {
        if (!isAttached_) {
            isAttached_ = true;
            for (u32 i = 0; i < models_.size(); i++) {
                layout->AttachLayout(FormatString("MODEL%d", i).c_str(), &models_[i]->layout_);
            }
        }
        for (u32 i = 0; i < models_.size(); i++) {
            if (i < species.size()) {
                models_[i]->isReady_ = false;
                models_[i]->species_ = species[i];
            } else {
                models_[i]->isReady_ = true;
                models_[i]->species_ = 0;
            }
            models_[i]->layout_.SetVisible(false);
            models_[i]->picture_.reset();
        }
        frame_ = 60 - models_.size();
    }
};

class CDlgCollectionItem : public IUIListItem {
public:
    CDlgCollectionItem(std::tr1::shared_ptr<CDlgCollectionItemModel> model, const std::vector<u16>& species)
        : model_(model), species_(species) {}

    virtual bool IsSelectable() const { return true; }
    virtual void Update(CUIList* list, CLayout* layout) { model_->Update(layout, species_); }

private:
    std::tr1::shared_ptr<CDlgCollectionItemModel> model_;
    std::vector<u16> species_;
};

inline std::set<u16> GetListedSpecies() {
    std::set<u16> species;
    int level = Clamp<int>(GetSaveSlot(-1)->data_.collectionLevel, 0, 2);
    if (level >= 0) {
        for (u16 i = 1; i <= 150; i++) {
            species.insert(i);
        }
    }
    if (level >= 1) {
        for (u16 i = 387; i <= 492; i++) {
            species.insert(i);
        }
    }
    if (IGameSession::GetInstance()->GetCollectionBox()->GetState(SECRET_SPECIES) == STATE_TAKEN) {
        species.insert(sSecretSpecies);
    }
    return species;
}

// The window while it is open
class CDlgCollectionImpl {
public:
    explicit CDlgCollectionImpl(int player)
        : player_(player), wantsClose_(0), isComplete_(false), manager_(new CUIManager), root_(new BUILayout),
          list_(new CUIList) {}

    void Load() {
        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        const char* const* paths = gCommonLayoutPaths;
        root_->Load(paths, "collection_root", fonts, false);
        list_->Load(paths, "collection_list", fonts, false);
        manager_->AddChild(root_);
        root_->AttachChild("COLLECTION_LIST", list_);
        list_->SetScrollMode(1);
        list_->GetScrollCallbacks().Add(
            std::tr1::bind(&CDlgCollectionImpl::OnScroll, this, std::tr1::placeholders::_1));
        model_.reset(new CDlgCollectionItemModel);
        model_->Load(false);
        manager_->SetFocus(list_.get());

        int takenCount = 0;
        CPiiCollectionBox* box = IGameSession::GetInstance()->GetCollectionBox();
        std::set<u16> species = GetListedSpecies();
        int total = species.size();
        u32 columns = model_->GetCount();
        while (!species.empty()) {
            std::vector<u16> line;
            while (line.size() < columns && !species.empty()) {
                u16 id = *species.begin();
                line.push_back(id);
                species.erase(species.begin());
                int state = box->GetState(id);
                if (state != STATE_DEFEATED && state == STATE_TAKEN) {
                    takenCount++;
                }
            }
            std::tr1::shared_ptr<CDlgCollectionItem> item(new CDlgCollectionItem(model_, line));
            list_->GetItems().push_back(item);
        }
        list_->Update();
        list_->GetLayout()->SetText("COMP_NUM_GOT", FormatString(L"%d", takenCount).c_str());
        list_->GetLayout()->SetText("COMP_NUM_MAX", FormatString(L"%d", total).c_str());
        isComplete_ = GetSaveSlot(-1)->data_.collectionLevel >= 1 && takenCount == total;
        fiber_.Start(std::tr1::bind(&CDlgCollectionImpl::Run, this), 0x8000);
    }

    void OnScroll(BUI* list) { PlaySE(SOUND_SCROLL); }

    void Run() {
        CFiber::YieldReady();
        if (isComplete_ && !IsGameFlagSet(FLAG_COMPLETE_SHOWN)) {
            PlaySE(SOUND_COMPLETE);
            msgWin_ = IDlgMsgWin::Create(false, true);
            const wchar_t* text = GetMessageOrEmpty(0x60075);
            msgWin_->OpenMessage(text);
            while (!msgWin_->IsMessageClosed()) {
                CFiber::Yield();
            }
            msgWin_.reset();
            SetGameFlag(FLAG_COMPLETE_SHOWN, 1);
        }
        root_->GetLayout()->PlayMotion("begin")->Wait();
        wantsClose_ = 0;
        for (;;) {
            IController* controller = IGameSession::GetInstance()->GetPlayer(player_)->GetController();
            if (controller != NULL && (controller->GetPressed() & (BUTTON_1 | BUTTON_2))) {
                wantsClose_ = 1;
            } else {
                manager_->SendInput(controller);
            }
            int wantsClose = wantsClose_;
            wantsClose_ = 0;
            if (wantsClose == 1) {
                break;
            }
            CFiber::Yield();
        }
        PlaySE(SOUND_CLOSE);
        root_->GetLayout()->PlayMotion("end")->Wait();
    }

    void CalcViewModels() { model_->CalcView(); }
    void CalcMtxModels() { model_->CalcMtx(); }
    void DrawModels() { model_->Draw(); }
    void CalcModels(void*& cell, u32& normalBit, u32& rareBit) { model_->Calc(cell, normalBit, rareBit); }

    int player_;
    int wantsClose_;
    bool isComplete_;
    std::tr1::shared_ptr<CUIManager> manager_;
    std::tr1::shared_ptr<BUILayout> root_;
    std::tr1::shared_ptr<CUIList> list_;
    std::tr1::shared_ptr<CDlgCollectionItemModel> model_;
    std::tr1::shared_ptr<IDlgMsgWin> msgWin_;
    CFiber fiber_;
};

} // namespace

#include "game/ui/Callbacks.h" // Here for the order of the functions

namespace {

class CDlgCollection : public IDlgCollection, public std::tr1::enable_shared_from_this<CDlgCollection> {
public:
    CDlgCollection() {}

    virtual bool Close() {
        if (impl_) {
            impl_->wantsClose_ = 1;
        }
        GetGameMap()->RemoveDialog(shared_from_this());
        return true;
    }

    virtual bool IsShown() { return impl_; }

    virtual bool Show(int player) {
        if (!impl_) {
            if (!GetGameMap()->AddDialog(shared_from_this())) {
                return false;
            }
            GetGameMap()->SetPaused(true);
            impl_.reset(new CDlgCollectionImpl(player));
            Load();
        }
        return true;
    }

    virtual void Calc() {
        u32 normalBit;
        u32 rareBit;
        void* cell;
        CDlgCollectionImpl* impl = impl_.get();
        if (impl_) {
            impl->manager_->Calc();
            impl->CalcModels(cell, normalBit, rareBit);
            if (impl->msgWin_) {
                impl->msgWin_->Calc();
            }
            impl->fiber_.Resume();
            if (impl_->fiber_.IsFinished()) {
                impl_.reset();
                GetGameMap()->RemoveDialog(shared_from_this());
            }
        }
    }

    virtual void CalcMtx() {
        CDlgCollectionImpl* impl = impl_.get();
        if (impl_) {
            impl->CalcMtxModels();
            if (impl->msgWin_) {
                impl->msgWin_->CalcMtx();
            }
        }
    }

    virtual void CalcView() {
        CDlgCollectionImpl* impl = impl_.get();
        if (impl_) {
            impl->CalcViewModels();
            if (impl->msgWin_) {
                impl->msgWin_->CalcView();
            }
        }
    }

    virtual void Draw() {
        CDlgCollectionImpl* impl = impl_.get();
        if (impl_) {
            impl->manager_->Draw();
            impl->DrawModels();
            if (impl->msgWin_) {
                impl->msgWin_->Draw();
            }
        }
    }

private:
    void Load() { impl_->Load(); }

    std::tr1::shared_ptr<CDlgCollectionImpl> impl_;
};

} // namespace

std::tr1::shared_ptr<IDlgCollection> IDlgCollection::Create(bool) {
    return std::tr1::shared_ptr<CDlgCollection>(new CDlgCollection);
}
