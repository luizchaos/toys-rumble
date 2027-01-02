#include "game/ui/IMsgBalloon.h"

#include <list>
#include <map>
#include <math.h>
#include <string>
#include <vector>

#include "game/audio/Sound.h"
#include "game/core/Math.h"
#include "game/input/IController.h"
#include "game/io/SaveData.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"
#include "game/session/CBattleRoyalBox.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/toys/CPiiTex.h"
#include "game/toys/CPlayerPii.h"
#include "game/toys/PiiSpeciesData.h"
#include "game/ui/BUILayout.h"
#include "game/ui/CUIManager.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldCamera.h"
#include "game/world/IGameMap.h"
#include "game/world/MapDesc.h"
#include "game/world/StageDesc.h"
#include "nw4r/lyt.h"
#include "nw4r/math.h"

#pragma dont_inline on

using nw4r::math::VEC3;

enum {
    SOUND_OPEN = 88,
    SOUND_CLOSE = 89,

    AREA_BATTLE_ROYAL = 7,
    MODE_EXTRA = 2,

    MAP_FLAG_CLEARED = 2,
    FLAG_EXTRA_BATTLE_ROYAL_HALF = 30,

    SPECIES_COUNT = 496,
    MODEL_COUNT = 18, // In the balloon of a stage
};

static const StageID sNoStage = {{-1, -1, -1, -1}};

template <typename A, typename B> std::wstring FormatText(const wchar_t* format, const A& first, const B& second) {
    NIntl::basic_formatter<wchar_t> formatter(format);
    return (formatter % first % second).str();
}

SavedMap* GetSavedMap(MapIndex index) {
    int mode = index.mode;
    int area = index.area;
    int stage = index.stage;
    int map = index.map;
    return &GetSaveSlot(-1)->data_.maps[mode][area][stage][map];
}

// Clearing the last map clears the stage
bool IsStageCleared(MapIndex index) {
    index.map = IGameSession::GetInstance()->GetStageDesc(index)->maps.size() - 1;
    return GetSavedMap(index)->HasFlags(MAP_FLAG_CLEARED);
}

int GetStageClearCount(MapIndex index) {
    int lastMap = IGameSession::GetInstance()->GetStageDesc(index)->maps.size() - 1;
    return Clamp(GetSaveSlot(-1)->data_.maps[index.mode][index.area][index.stage][lastMap].GetClearCount(), 0, 999);
}

// Only the balloon of the nearest object to a player is on the screen
class CMsgBalloon : public IMsgBalloon, public std::tr1::enable_shared_from_this<CMsgBalloon> {
public:
    struct Entry {
        Entry() : position(0.0f, 0.0f, 0.0f) {}
        Entry(const Entry& other) {
            text = other.text;
            position = other.position;
        }

        void RemoveFlags(u32 mask) { flags &= ~mask; }

        std::tr1::weak_ptr<BWorldObj> object;
        std::wstring text;
        VEC3 position; // From the object when there is one
        float distanceScale;
        u32 flags;
        StageID stage; // For the warp zones
    };

    typedef std::list<Entry> EntryList;
    typedef std::vector<std::tr1::shared_ptr<CPiiTex> > TextureList;
    typedef std::vector<std::tr1::shared_ptr<BUILayout> > LayoutList;

    virtual bool Close() { return true; }

    virtual bool IsShown(int index) {
        Entry* entry = nearest_[index];
        return entry != NULL && current_ == entry;
    }

    virtual void Register(BWorldObj* object, const wchar_t* text, float radius) {
        EntryList::iterator it;
        Entry entry;
        entries_.push_back(Entry());
        it = --entries_.end();
        it->object = object->shared_from_this();
        it->position.x = 0.0f;
        it->position.y = 0.0f;
        it->position.z = 0.0f;
        it->distanceScale = 1.0f / (radius * radius);
        it->text = text;
        it->stage = sNoStage;
    }

    virtual void Add(const wchar_t* text, float z, float x) {
        EntryList::iterator it;
        Entry entry;
        entries_.push_back(Entry());
        it = --entries_.end();
        it->position.x = x;
        it->position.y = 0.0f;
        it->position.z = z;
        it->distanceScale = 1.0f;
        it->text = text;
        it->stage = sNoStage;
    }

    virtual void RegisterWarpZone(BWorldObj* object, float radius, const StageID& stage) {
        EntryList::iterator it;
        Entry entry;
        entries_.push_back(Entry());
        it = --entries_.end();
        it->object = object->shared_from_this();
        it->position.x = 0.0f;
        it->position.y = 0.0f;
        it->position.z = 0.0f;
        it->distanceScale = 1.0f / (radius * radius);
        it->text = L"";
        it->stage = stage;
    }

    virtual void SetOffset(BWorldObj* object, const VEC3& offset) {
        EntryList::iterator it;
        for (it = entries_.begin(); it != entries_.end(); ++it) {
            if (it->object.lock().get() == object) {
                it->position = offset;
                break;
            }
        }
    }

    virtual void Calc() {
        BWorld* world = GetGameMap()->GetWorld();
        if (world == NULL) {
            return;
        }
        BWorldCamera* camera = world->GetCurrentCamera();
        if (camera == NULL) {
            return;
        }
        if (entries_.size() == 0) {
            return;
        }

        if (endMotion_) {
            if (!endMotion_->IsFinished(false)) {
                Move(camera, layout_->GetLayout(), NULL);
            } else {
                layout_->GetLayout()->SetVisible(false);
                endMotion_.reset();
            }
        }
        if (!isEnabled_) {
            return;
        }

        // A player that comes to an object has priority over the one with the current balloon
        Entry* best = NULL;
        VEC3 bestPosition;
        int bestPlayer = -1;
        IDlg* dialog = GetGameMap()->GetOpenDialog();
        if (dialog == NULL || dialog == this) {
            for (int i = 0; i < 4; i++) {
                CPlayerPii* toy = IGameSession::GetInstance()->GetPlayer(i)->GetToy();
                if (toy == NULL || toy->GetData()->GetHealth() <= 0) {
                    nearest_[i] = NULL;
                    continue;
                }

                Entry* nearest = NULL;
                VEC3 nearestPosition;
                float nearestDistance = 1.0f;
                EntryList::iterator it;
                for (it = entries_.begin(); it != entries_.end(); ++it) {
                    VEC3 position(it->position);
                    std::tr1::shared_ptr<BWorldObj> object = it->object.lock();
                    if (object) {
                        if (!object->IsVisible()) {
                            continue;
                        }
                        position += object->GetCurrentPosition();
                    }
                    // From a point in front of the toy
                    const VEC3& toyPosition = toy->GetCurrentPosition();
                    float sin;
                    float cos;
                    nw4r::math::SinCosFIdx(&sin, &cos, 0.71111112f * toy->GetRotation());
                    float z = position.z - (toyPosition.z + 0.33f * cos);
                    float x = position.x - (toyPosition.x + 0.33f * sin);
                    float distance = (z * z + x * x) * it->distanceScale;
                    if (distance < nearestDistance) {
                        nearestDistance = distance;
                        nearest = &*it;
                        nearestPosition = position;
                    }
                }

                if (nearest_[i] != nearest) {
                    nearest_[i] = nearest;
                    if (nearest != NULL) {
                        best = nearest;
                        bestPosition = nearestPosition;
                        bestPlayer = i;
                    }
                } else if (nearest != NULL && best == NULL && currentPlayer_ == i) {
                    best = nearest;
                    bestPosition = nearestPosition;
                    bestPlayer = i;
                }
            }
        }

        if (best == NULL) {
            if (closeDelay_ > 0) {
                closeDelay_--;
            } else if (current_ != NULL) {
                endMotion_ = layout_->GetLayout()->PlayMotion("end");
                PlaySE(SOUND_CLOSE);
                current_ = NULL;
            }
            Move(camera, layout_->GetLayout(), NULL);
        } else {
            if (current_ != best) {
                if (current_ != NULL) {
                    current_->RemoveFlags(1);
                    current_ = NULL;
                }
                position_ = bestPosition;
            }
            bool isLow;
            Move(camera, layout_->GetLayout(), &isLow);
            if (current_ == NULL) {
                layout_->GetLayout()->SetVisible(true);
                layout_->GetLayout()->PlayMotion("begin");
                PlaySE(SOUND_OPEN);
                layout_->GetLayout()->SetVisible("above", isLow);
                layout_->GetLayout()->SetVisible("below", !isLow);
                layout_->RemoveChild(messageLayout_);
                messageLayout_->GetLayout()->Detach();
                layout_->RemoveChild(warpLayout_);
                warpLayout_->GetLayout()->Detach();
                if (best->stage.value != 0xFFFFFFFF) {
                    if (best->stage.stage == AREA_BATTLE_ROYAL) {
                        ShowBattleRoyal(best->stage);
                    } else {
                        ShowStage(best->stage);
                    }
                    warpLayout_->GetLayout()->SetText(
                        "TITLE", GetMessageOrEmpty(gStageAreas[best->stage.stage].message));
                    layout_->AttachChild(isLow ? "above_site" : "below_site", warpLayout_);
                } else {
                    messageLayout_->GetLayout()->SetText("TEXT", best->text.c_str());
                    bool canTalk = false;
                    {
                        std::tr1::shared_ptr<BWorldObj> object = best->object.lock();
                        if (object) {
                            CPpuEngine* engine = object->GetEngine();
                            if (engine != NULL && engine->HasCallback(1)) {
                                canTalk = true;
                            }
                        }
                    }
                    messageLayout_->GetLayout()->SetVisible("button", canTalk);
                    layout_->AttachChild(isLow ? "above_site" : "below_site", messageLayout_);
                }
                current_ = best;
                currentPlayer_ = bestPlayer;
                endMotion_.reset();
                talkDelay_ = 1;
            }

            if (closeDelay_ != 1) {
                closeDelay_ = 1;
            }

            if (talkDelay_ > 0) {
                talkDelay_--;
            } else {
                std::tr1::shared_ptr<BWorldObj> object = best->object.lock();
                if (object) {
                    CPlayer* player = IGameSession::GetInstance()->GetPlayer(bestPlayer);
                    CPlayerPii* toy = player->GetToy();
                    IController* controller = player->GetController();
                    if (controller != NULL && controller->IsConnected() && (controller->GetPressed() & BUTTON_2)) {
                        toy->GetEngine();
                        CPpuEngine::Message message;
                        message.sender = toy->GetID();
                        message.argument.SetInt(0);
                        message.id = 1;
                        CPpuEngine* engine = object->GetEngine();
                        if (engine != NULL) {
                            engine->SendMessage(message);
                        }
                    }
                }
            }
        }

        TextureList::iterator it;
        for (it = textures_.begin(); it != textures_.end(); ++it) {
            (*it)->Calc();
        }
        manager_->Calc();
    }

    virtual void CalcMtx() {
        TextureList::iterator it;
        if (current_ != NULL && current_->stage.value != 0xFFFFFFFF) {
            for (it = textures_.begin(); it != textures_.end(); ++it) {
                (*it)->CalcMtx();
            }
        }
    }

    virtual void CalcView() {
        TextureList::iterator it;
        if (current_ != NULL && current_->stage.value != 0xFFFFFFFF) {
            for (it = textures_.begin(); it != textures_.end(); ++it) {
                (*it)->CalcView();
            }
        }
    }

    virtual void Draw() { manager_->Draw(); }

    virtual void Show(bool isShown) {
        if (isEnabled_ == isShown) {
            return;
        }
        isEnabled_ = isShown;
        if (isShown) {
            nearest_[0] = NULL;
            nearest_[1] = NULL;
            nearest_[2] = NULL;
            nearest_[3] = NULL;
            current_ = NULL;
            currentPlayer_ = -1;
            talkDelay_ = 5;
            endMotion_.reset();
        } else {
            layout_->GetLayout()->SetVisible(false);
            endMotion_ = layout_->GetLayout()->PlayMotion("end");
            PlaySE(SOUND_CLOSE);
        }
    }

    void Load(bool background) {
        current_ = NULL;
        currentPlayer_ = -1;
        isEnabled_ = false;
        Show(true);

        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        manager_.reset(new CUIManager);
        layout_.reset(new BUILayout);
        manager_->AddChild(layout_);
        const char* const* paths = gCommonLayoutPaths;
        layout_->Load(paths, "msg_balloon", fonts, background);
        messageLayout_.reset(new BUILayout);
        messageLayout_->Load(paths, "msg_balloon_msg", fonts, background);
        warpLayout_.reset(new BUILayout);
        warpLayout_->Load(paths, "msg_balloon_warp", fonts, background);

        // The other texts are the Japanese ones
        warpLayout_->SetText("LABEL_c", GetMessageOrEmpty(0x600C8, L"なかまに できる \x30DD\x30B1\x30E2\x30F3"));
        warpLayout_->SetText("UNKNOWN_c", GetMessageOrEmpty(0x600C5, L"まだ クリアしていません"));
        warpLayout_->SetText("LABEL_CLEAR_BR", GetMessageOrEmpty(0x600CA, L"クリアタイム"));
        warpLayout_->SetText("EXTRA_c",
                             GetMessageOrEmpty(0x600CB,
                                               L"いろんな \x30DD\x30B1\x30E2\x30F3が とうじょうします"));
        warpLayout_->SetText("CLEAR_00", GetMessageOrEmpty(0x600C6, L"クリア"));

        for (int i = 0; i < MODEL_COUNT; i++) {
            std::tr1::shared_ptr<BUILayout> model(new BUILayout);
            model->Load(paths, "msg_balloon_warp_model", fonts, background);
            modelLayouts_.push_back(model);
            std::string name = FormatString("MODEL%02d", i);
            warpLayout_->AttachChild(name.c_str(), model);
        }

        layout_->AttachChild("above_site", warpLayout_);
        layout_->AttachChild("below_site", messageLayout_);
        layout_->GetLayout()->SetVisible(false);
    }

private:
    // `isLow` receives true for the lower half of the screen, where the balloon has to be above the object
    void Move(BWorldCamera* camera, CLayout* layout, bool* isLow) {
        nw4r::math::MTX34 view;
        nw4r::math::MTX44 projection;
        camera->GetG3dCamera().GetCameraMtx(&view);
        camera->GetG3dCamera().GetProjectionMtx(&projection);
        VEC3 position(position_);
        nw4r::math::VEC3Transform(&position, &view, &position);
        nw4r::math::VEC3TransformCoord(&position, &projection, &position);
        const nw4r::ut::Rect& rect = layout->GetViewRect();
        position.x = position.x * rect.GetWidth() / 2.0f;
        position.y = -position.y * rect.GetHeight() / 2.0f;
        position.z = 0.0f;
        layout->FindPane("root")->SetTranslate(position);
        layout->SetMoved();
        if (isLow != NULL) {
            *isLow = position.y <= 0.0f;
        }
    }

    void ShowBattleRoyal(StageID stage) {
        MapIndex& index = reinterpret_cast<MapIndex&>(stage);
        int clearCount = GetStageClearCount(index);
        if (stage.mode == MODE_EXTRA) {
            CLayout* layout = warpLayout_->GetLayout();
            layout->SetVisible("BATTLE", false);
            layout->SetVisible("KNOWN", false);
            layout->SetVisible("UNKNOWN", true);
            layout->SetVisible("EXTRA", false);
            layout->SetVisible("CLEAR", false);
            // Each round has two halves
            int progress;
            if (clearCount > 1) {
                progress = 9;
            } else {
                progress = (s8)static_cast<u8>(GetSaveSlot(-1)->data_.extraBattleRoyalMaxRound) * 2 +
                           IsGameFlagSet(FLAG_EXTRA_BATTLE_ROYAL_HALF) - 1;
            }
            if (progress > 1) {
                layout->SetText("UNKNOWN", FormatText(GetMessageOrEmpty(0x600CC, L"さいこうきろく {1}-{2}"),
                                                      progress / 2, progress % 2 + 1)
                                               .c_str());
            }
        } else {
            float bestTime =
                IGameSession::GetInstance()->GetBattleRoyalBox()->GetData(index.mode, index.area)->GetBestTime();
            int time = ceil(100.0f * bestTime);
            bool isCleared = clearCount > 0;
            CLayout* layout = warpLayout_->GetLayout();
            layout->SetVisible("BATTLE", isCleared);
            layout->SetVisible("KNOWN", false);
            layout->SetVisible("UNKNOWN", !isCleared);
            layout->SetVisible("EXTRA", false);
            layout->SetVisible("CLEAR", isCleared);
            if (isCleared) {
                layout->SetText("CLEAR", NIntl::FormatMessage(GetMessageOrEmpty(0x600C7), clearCount).c_str());
                int minutes = time / 100 / 60;
                int seconds = time / 100 % 60;
                int hundredths = time % 100;
                NIntl::basic_formatter<wchar_t> formatter(GetMessageOrEmpty(0x70010, L"{1}'{2}\"{3}"));
                formatter % minutes;
                formatter.SetNextFormat(L"%02d") % seconds;
                formatter.SetNextFormat(L"%02d") % hundredths;
                layout->SetText("TIME", formatter.c_str());
            }
        }
    }

    void ShowStage(StageID stage) {
        bool isExtra = stage.mode == MODE_EXTRA;
        if (!isExtra) {
            ShowStageToys(stage);
        }
        int clearCount = GetStageClearCount(reinterpret_cast<MapIndex&>(stage));
        bool isCleared = clearCount > 0;
        CLayout* layout = warpLayout_->GetLayout();
        layout->SetVisible("BATTLE", false);
        layout->SetVisible("KNOWN", !isExtra && isCleared);
        layout->SetVisible("UNKNOWN", !isExtra && !isCleared);
        layout->SetVisible("EXTRA", isExtra);
        layout->SetVisible("CLEAR", clearCount > 0);
        if (isCleared) {
            layout->SetText("CLEAR", NIntl::FormatMessage(GetMessageOrEmpty(0x600C7), clearCount).c_str());
        }
    }

    // The toys that the player can find in the stage. Before the player clears their map, they are unknown.
    void ShowStageToys(StageID stage) {
        std::map<int, bool> toys;
        MapIndex& index = reinterpret_cast<MapIndex&>(stage);
        bool isAnyCleared = false;
        bool areAllCleared = true;
        for (int i = 1; i < 10; i++) {
            index.map = i;
            MapDesc* desc = IGameSession::GetInstance()->GetMapDesc(index);
            if (desc == NULL) {
                continue;
            }
            bool isCleared = GetSavedMap(index)->HasFlags(MAP_FLAG_CLEARED);
            isAnyCleared |= isCleared;
            areAllCleared &= isCleared;
            CValueTable* enemies = &desc->enemies;
            for (int row = 0; row < enemies->GetRowCount(); row++) {
                if (enemies->Get(row, 2)->ToInt() == 7) {
                    continue;
                }
                u16 first = enemies->Get(row, 0)->ToInt();
                u16 second = enemies->Get(row, 1)->ToInt();
                if (1 <= first && first < SPECIES_COUNT) {
                    if (toys.find(first) == toys.end()) {
                        toys[first] = isCleared;
                    } else {
                        toys[first] |= isCleared;
                    }
                }
                if (1 <= second && second < SPECIES_COUNT) {
                    if (toys.find(second) == toys.end()) {
                        toys[second] = isCleared;
                    } else {
                        toys[second] |= isCleared;
                    }
                }
            }
        }

        bool isStageCleared = IsStageCleared(index);
        unsigned long total = toys.size();
        if (total > MODEL_COUNT) {
            total = MODEL_COUNT;
        }
        textures_.resize(total);

        CPiiCollectionBox* box = IGameSession::GetInstance()->GetCollectionBox();
        u32 place = 0;
        std::map<int, bool>::iterator it;
        bool hasKnown = false;
        for (it = toys.begin(); it != toys.end(); ++it) {
            if (it->second) {
                int state = box->GetState(it->first);
                if (state == CPiiCollectionBox::STATE_DEFEATED || state == CPiiCollectionBox::STATE_OWNED) {
                    hasKnown = true;
                }
            }
        }

        int ownedCount = 0;
        for (it = toys.begin(); it != toys.end(); ++it) {
            u16 species = it->first;
            const PiiSpeciesData* speciesData = GetSpeciesData(species, 0);
            std::tr1::shared_ptr<CPiiPersonalData> toy;
            toy = CreateToy(IGameSession::GetInstance()->GetOwnerInfo(), speciesData, 0);
            std::tr1::shared_ptr<CPiiTex> texture;
            texture.reset(new CPiiTex(toy, 256, 256));
            textures_[place] = texture;
            modelLayouts_[place]->SetVisible(true);
            int state = box->GetState(species);
            modelLayouts_[place]->GetLayout()->SetTexture("PII_TEX", texture->GetTexMap(), -1);
            modelLayouts_[place]->GetLayout()->SetTexture("PII_TEX_GRAY", texture->GetTexMap(), -1);
            bool isOwned = false;
            bool isDefeated = false;
            bool isUnknown = false;
            if (hasKnown) {
                if (it->second) {
                    switch (state) {
                    case CPiiCollectionBox::STATE_OWNED:
                        isOwned = true;
                        ownedCount++;
                        break;
                    case CPiiCollectionBox::STATE_DEFEATED:
                        isDefeated = true;
                        break;
                    case CPiiCollectionBox::STATE_UNKNOWN:
                    case CPiiCollectionBox::STATE_SEEN:
                        isUnknown = true;
                        break;
                    }
                } else {
                    isUnknown = true;
                }
            }
            modelLayouts_[place]->GetLayout()->SetVisible("PII_TEX", isOwned);
            modelLayouts_[place]->GetLayout()->SetVisible("PII_TEX_GRAY", isDefeated);
            nw4r::lyt::Pane* pane = modelLayouts_[place]->GetLayout()->FindPane("NOT_YET");
            if (pane != NULL) {
                modelLayouts_[place]->GetLayout()->SetVisible(pane, isOwned);
                const char* motion = isOwned ? "pii_not_yet" : "init";
                modelLayouts_[place]->GetLayout()->PlayMotion(motion, pane, 0.0f, 1.0f);
            }
            modelLayouts_[place]->GetLayout()->SetVisible("PII_UNKNOWN", isUnknown);
            place++;
            if (place >= MODEL_COUNT) {
                break;
            }
        }
        for (; place < MODEL_COUNT; place++) {
            modelLayouts_[place]->SetVisible(false);
        }
        total = toys.size();
        warpLayout_->GetLayout()->SetText("OBTAIN",
                                          FormatText(GetMessageOrEmpty(0x600C9), ownedCount, total).c_str());
    }

    bool isEnabled_;
    int talkDelay_; // In frames
    int closeDelay_;
    std::tr1::shared_ptr<CUIManager> manager_;
    std::tr1::shared_ptr<BUILayout> layout_;
    std::tr1::shared_ptr<BUILayout> messageLayout_;
    std::tr1::shared_ptr<BUILayout> warpLayout_;
    LayoutList modelLayouts_;
    TextureList textures_;
    EntryList entries_;
    Entry* current_;
    int currentPlayer_;
    Entry* nearest_[4]; // To each player
    VEC3 position_;
    CLayout::MotionPtr endMotion_;
};

std::tr1::shared_ptr<IMsgBalloon> IMsgBalloon::Create(bool background) {
    std::tr1::shared_ptr<CMsgBalloon> balloon(new CMsgBalloon);
    balloon->Load(background);
    return balloon;
}
