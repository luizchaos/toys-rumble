// The functions that the scripts use for the rest of the game: the windows, the timer, the saved values and the maps
#include <algorithm>
#include <math.h>

#include "game/core/LuckyNumber.h"
#include "game/core/MainLoop.h"
#include "game/core/Math.h"
#include "game/graphics/IPostEffect.h"
#include "game/io/CFileData.h"
#include "game/io/CStatistic.h"
#include "game/io/SaveData.h"
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptArguments.h"
#include "game/session/CBattleRoyalBox.h"
#include "game/session/IGameSession.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiCollectionBox.h"
#include "game/ui/IBattleRoyalDisplay.h"
#include "game/ui/IComboDisplay.h"
#include "game/ui/IDlgCollection.h"
#include "game/ui/IDlgInfo.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/ui/IDlgPiiList.h"
#include "game/ui/IDlgPiiSelector.h"
#include "game/ui/IEnemyInfo.h"
#include "game/ui/IMiniMap.h"
#include "game/ui/IMoneyLifeDisplay.h"
#include "game/ui/IMsgBalloon.h"
#include "game/ui/INoticeDisplay.h"
#include "game/ui/INumericInput.h"
#include "game/ui/ITutorialMsg.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldCamera.h"
#include "game/world/BWorldLightSet.h"
#include "game/world/CDividedGround.h"
#include "game/world/CSimpleGround.h"
#include "game/world/IGameEnding.h"
#include "game/world/IGameMap.h"
#include "game/world/IGameStage.h"
#include "game/world/StageDesc.h"
#include "revolution/enc.h"

std::tr1::shared_ptr<CFileData> LoadEventFile(CPpuEngine* engine, const char* path);

static wchar_t sTextBuffer[1024];

static inline const wchar_t* GetScriptText(NPpu::CEngine* engine, const NPpu::CValue& value) {
    const wchar_t* text;
    if (value.IsString()) {
        const char* narrow = engine->ToString(value);
        s32 length;
        ENCConvertStringSjisToUnicode(NULL, &length, reinterpret_cast<const u8*>(narrow), NULL);
        if (length > 1023) {
            length = 1023;
        }
        sTextBuffer[length] = L'\0';
        ENCConvertStringSjisToUnicode(reinterpret_cast<u16*>(sTextBuffer), &length, reinterpret_cast<const u8*>(narrow),
                                      NULL);
        text = sTextBuffer;
    } else {
        text = value.IsWString() ? engine->ToWString(value) : L"???";
    }
    return text;
}

static inline const wchar_t* PopScriptText(NPpu::CEngine* engine) {
    const wchar_t* text;
    NPpu::CValue value;
    engine->Pop(value);
    if (value.IsString()) {
        const char* narrow = engine->ToString(value);
        s32 length;
        ENCConvertStringSjisToUnicode(NULL, &length, reinterpret_cast<const u8*>(narrow), NULL);
        if (length > 1023) {
            length = 1023;
        }
        sTextBuffer[length] = L'\0';
        ENCConvertStringSjisToUnicode(reinterpret_cast<u16*>(sTextBuffer), &length, reinterpret_cast<const u8*>(narrow),
                                      NULL);
        text = sTextBuffer;
    } else {
        text = value.IsWString() ? engine->ToWString(value) : L"???";
    }
    return text;
}

int LoadEvent(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::string name(PopText(game));
    std::string path = "5:/event/" + name + ".arc";
    std::tr1::shared_ptr<CFileData> file = LoadEventFile(game, path.c_str());
    if (file && file->IsLoaded()) {
        BWorld* world = game->GetWorld();
        if (world) {
            BWorldCamera* camera = world->GetCurrentCamera();
            if (camera) {
                camera->LoadAnimations((path + "/event.brres").c_str(), false);
            }
            std::vector<BWorldObj*> objects = world->GetObjects(BWorldLightSet::TYPE);
            for (std::vector<BWorldObj*>::iterator it = objects.begin(); it != objects.end(); ++it) {
                BWorldLightSet* lights = DynamicCast<BWorldLightSet>(*it);
                lights->LoadAnimations((path + "/event.brres").c_str(), false);
            }
        }
        game->PushInt(true);
    } else {
        game->PushInt(false);
    }
    return 0;
}

std::tr1::shared_ptr<CFileData> LoadEventFile(CPpuEngine* engine, const char* path) {
    return engine->LoadFile(path, false);
}

int LoadEventPlaces(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    const char* prefix = PopText(game);
    const char* animationName = PopText(game);
    std::string name(PopText(game));
    std::string path = "5:/event/" + name + ".arc/event.brres";
    game->PushInt(game->LoadPlaces(path.c_str(), animationName, prefix, false));
    return 0;
}

int GetEventPlace(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    NPpu::CValue* values = game->PopReference();
    u32 index = game->PopInt();
    if (index < game->GetPlaceCount()) {
        const nw4r::math::MTX34& mtx = game->GetPlace(index);
        for (int i = 0; i < 12; ++i) {
            values[i].SetFloat(mtx.a[i]);
        }
        game->PushInt(true);
    } else {
        game->PushInt(false);
    }
    return 0;
}

int ShowCongratulations(NPpu::CEngine* engine) {
    dynamic_cast<IGameEnding*>(GetGameMap())->ShowCongratulations();
    engine->PushNull();
    return 0;
}

int HideCongratulations(NPpu::CEngine* engine) {
    dynamic_cast<IGameEnding*>(GetGameMap())->HideCongratulations();
    engine->PushNull();
    return 0;
}

int SetStaffText(NPpu::CEngine* engine) {
    const wchar_t* text = engine->PopWString();
    dynamic_cast<IGameEnding*>(GetGameMap())->SetStaffText(text);
    engine->PushNull();
    return 0;
}

int ShowStaff(NPpu::CEngine* engine) {
    dynamic_cast<IGameEnding*>(GetGameMap())->ShowStaff();
    engine->PushNull();
    return 0;
}

int HideStaff(NPpu::CEngine* engine) {
    dynamic_cast<IGameEnding*>(GetGameMap())->HideStaff();
    engine->PushNull();
    return 0;
}

int IsStaffOver(NPpu::CEngine* engine) {
    IGameEnding* ending = dynamic_cast<IGameEnding*>(GetGameMap());
    engine->PushInt(!ending || ending->IsStaffOver());
    return 0;
}

int ShowNextButton(NPpu::CEngine* engine) {
    dynamic_cast<IGameEnding*>(GetGameMap())->ShowNextButton();
    engine->PushNull();
    return 0;
}

int HideNextButton(NPpu::CEngine* engine) {
    dynamic_cast<IGameEnding*>(GetGameMap())->HideNextButton();
    engine->PushNull();
    return 0;
}

int IsNextButtonShown(NPpu::CEngine* engine) {
    IGameEnding* ending = dynamic_cast<IGameEnding*>(GetGameMap());
    engine->PushInt(!ending || ending->IsNextButtonShown());
    return 0;
}

// A password that depends on the console and the slot
int GetLuckyNumber(NPpu::CEngine* engine) {
    NPpu::CValue* values = engine->PopReference();
    u64 number = 0;
    for (int i = 0; i < 6; ++i) {
        number = (number << 8) | reinterpret_cast<u8*>(&GetSaveSlot(-1)->data_.consoleIDHigh)[i];
    }
    number = number * 3 + GetSlotIndex();
    u16 parts[5] = {};
    parts[0] = (number / 10000 / 10000 / 10000) % 10000;
    parts[1] = (number / 10000 / 10000) % 10000;
    parts[2] = (number / 10000) % 10000;
    parts[3] = number % 10000;
    ScrambleLuckyNumber(parts);
    parts[4] = CalculateLuckyNumberCheck(parts, gLuckyNumberTable);
    for (int i = 0; i < 5; ++i) {
        values[i].SetInt(parts[i]);
    }
    engine->PushNull();
    return 0;
}

// The scripts keep the index of a map in one number
int GetCurrentMapIndex(NPpu::CEngine* engine) {
    const MapIndex& index = GetGameMap()->GetMapDesc().index;
    engine->PushInt(*reinterpret_cast<const u32*>(&index));
    return 0;
}

#pragma push
#pragma opt_dead_assignments off
int MakeMapIndex(NPpu::CEngine* engine) {
    u8 map = engine->PopInt();
    int stage = engine->PopInt();
    int area = engine->PopInt();
    int mode = engine->PopInt();
    MapIndex index = {};
    index.mode = mode;
    index.area = area;
    index.stage = stage;
    index.map = map;
    engine->PushInt(*reinterpret_cast<int*>(&index));
    return 0;
}
#pragma pop

int GetMapOfIndex(NPpu::CEngine* engine) {
    int value = engine->PopInt();
    MapIndex index = *reinterpret_cast<const MapIndex*>(&value);
    engine->PushInt(index.map);
    return 0;
}

int IsInBattleRoyal(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(IsBattleRoyalMap(map->GetMapDesc().index));
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int IsInLobby(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(IsLobbyMap(map->GetMapDesc().index));
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int ShowNotice(NPpu::CEngine* engine) {
    int kind = engine->PopInt();
    GetGameMap()->GetNoticeDisplay()->Show(kind);
    engine->PushNull();
    return 0;
}

int CloseNotice(NPpu::CEngine* engine) {
    GetGameMap()->GetNoticeDisplay()->Close();
    engine->PushNull();
    return 0;
}

int IsNoticeShown(NPpu::CEngine* engine) {
    engine->PushInt(GetGameMap()->GetNoticeDisplay()->IsShown());
    return 0;
}

int GetNoticeKind(NPpu::CEngine* engine) {
    engine->PushInt(GetGameMap()->GetNoticeDisplay()->GetKind());
    return 0;
}

int AddNoticeEnemy(NPpu::CEngine* engine) {
    int count = engine->PopInt();
    const PiiSpeciesData* speciesData = static_cast<CPpuEngine*>(engine)->PopSpeciesData();
    GetGameMap()->GetNoticeDisplay()->AddEnemy(speciesData, count);
    engine->PushNull();
    return 0;
}

int SetNoticeMoney(NPpu::CEngine* engine) {
    int money = engine->PopInt();
    GetGameMap()->GetNoticeDisplay()->SetMoney(money);
    engine->PushNull();
    return 0;
}

int SetNoticeTime(NPpu::CEngine* engine) {
    float seconds = engine->PopFloat();
    GetGameMap()->GetNoticeDisplay()->SetTime(seconds);
    engine->PushNull();
    return 0;
}

int SetMiniMapShown(NPpu::CEngine* engine) {
    bool isShown = engine->PopInt() != 0;
    IMiniMap* miniMap = GetGameMap()->GetMiniMap();
    if (miniMap) {
        if (isShown) {
            miniMap->Show();
        } else {
            miniMap->Hide();
        }
    }
    engine->PushNull();
    return 0;
}

int ShowToySelector(NPpu::CEngine* engine) {
    bool isShown = engine->PopInt() != 0;
    int player = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->GetDlgPiiSelector()->Show(player, isShown);
    }
    engine->PushNull();
    return 0;
}

int IsToySelectorShown(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgPiiSelector()->IsShown(player));
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int ShowEntrance(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->GetDlgPiiSelector()->ShowEntrance();
    }
    engine->PushNull();
    return 0;
}

int IsEntranceShown(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgPiiSelector()->IsEntranceShown());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int CanPlayerReplaceToy(NPpu::CEngine* engine) {
    int player = engine->PopInt();
    if (GetActiveGameMap()) {
        engine->PushInt(IGameSession::GetInstance()->CanReplaceToy(player));
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int ShowScriptMessage(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    if (window) {
        const wchar_t* text = PopScriptText(engine);
        window->OpenMessage(text);
        engine->PushInt(true);
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int OpenScriptMessage(NPpu::CEngine* engine, bool hasPlayer, bool hasImage) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    if (window) {
        const char* imageName = NULL;
        if (hasImage) {
            imageName = PopText(engine);
        }
        const wchar_t* text = PopScriptText(engine);
        int player = -1;
        if (hasPlayer) {
            player = engine->PopInt();
        }
        window->SetPlayer(player);
        if (hasImage) {
            window->OpenMessageWithImage(text, imageName);
        } else {
            window->OpenMessage(text);
        }
        engine->PushInt(true);
    } else {
        engine->Drop(hasPlayer + hasImage + 1);
        engine->PushInt(false);
    }
    return 0;
}

int OpenMessage(NPpu::CEngine* engine) {
    return OpenScriptMessage(engine, false, false);
}

int OpenPlayerMessage(NPpu::CEngine* engine) {
    return OpenScriptMessage(engine, true, false);
}

int OpenMessageWithImage(NPpu::CEngine* engine) {
    return OpenScriptMessage(engine, false, true);
}

int OpenPlayerMessageWithImage(NPpu::CEngine* engine) {
    return OpenScriptMessage(engine, true, true);
}

int IsMessageClosed(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    engine->PushInt(window ? window->IsMessageClosed() : true);
    return 0;
}

int OpenScriptQuestion(NPpu::CEngine* engine, bool hasPlayer, bool hasDefault) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    if (window) {
        if (hasDefault) {
            window->SetDefaultAnswer(engine->PopInt() != 0);
        }
        const wchar_t* text = PopScriptText(engine);
        int player = -1;
        if (hasPlayer) {
            player = engine->PopInt();
        }
        window->SetPlayer(player);
        window->OpenQuestion(text);
        engine->PushInt(true);
    } else {
        engine->Drop(hasPlayer + hasDefault + 1);
        engine->PushInt(false);
    }
    return 0;
}

int OpenQuestion(NPpu::CEngine* engine) {
    return OpenScriptQuestion(engine, false, false);
}

int OpenPlayerQuestion(NPpu::CEngine* engine) {
    return OpenScriptQuestion(engine, true, false);
}

int OpenQuestionWithDefault(NPpu::CEngine* engine) {
    return OpenScriptQuestion(engine, false, true);
}

int OpenPlayerQuestionWithDefault(NPpu::CEngine* engine) {
    return OpenScriptQuestion(engine, true, true);
}

int IsQuestionClosed(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    engine->PushInt(window ? window->IsQuestionClosed() : true);
    return 0;
}

int GetAnswer(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    engine->PushInt(window ? window->GetAnswer() : false);
    return 0;
}

// Each choice has two arguments
static inline void SetChoices(IDlgMsgWin* window, NPpu::CEngine* engine, int count) {
    for (int i = 0; i < count / 2; ++i) {
        NPpu::CValue label;
        NPpu::CValue help;
        engine->GetArgument(-1 - (i * 2 - count), label);
        engine->GetArgument(count - 2 - i * 2, help);
        std::wstring labelText(GetScriptText(engine, label));
        window->SetChoice(i, labelText.c_str(), GetScriptText(engine, help));
    }
}

static inline void OpenChoicesWithTitle(IDlgMsgWin* window, NPpu::CEngine* engine, const NPpu::CValue& title) {
    window->OpenChoices(GetScriptText(engine, title));
}

// The arguments are: the player (optional), the title, the default choice, how many choices to use, and the choices
int OpenScriptChoices(NPpu::CEngine* engine, bool hasDefault, bool hasCount) {
    int argumentCount = engine->FetchArgumentCount();
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    if (window) {
        int player = -1;
        int count = argumentCount - 1;
        int argument = argumentCount - 1;
        NPpu::CValue title;
        engine->GetArgument(argument, title);
        if (title.IsInt()) {
            player = title.ToInt();
            --argument;
            --count;
            engine->GetArgument(argument, title);
        }
        if (hasDefault) {
            --count;
        }
        if (hasCount) {
            --count;
        }
        if (count >= 2 && count % 2 == 0) {
            if (hasDefault) {
                NPpu::CValue value;
                engine->GetArgument(--argument, value);
                window->SetDefaultChoice(value.ToInt());
            }
            if (hasCount) {
                NPpu::CValue value;
                engine->GetArgument(--argument, value);
                int unused = argument - 2 * value.ToInt();
                if (unused < 0 || unused >= count) {
                    unused = 0;
                }
                argumentCount -= unused;
                count -= unused;
                engine->Drop(unused);
            }
            SetChoices(window, engine, count);
            window->SetPlayer(player);
            OpenChoicesWithTitle(window, engine, title);
        }
    }
    engine->Drop(argumentCount);
    engine->PushNull();
    return 0;
}

int OpenSomeChoicesWithDefault(NPpu::CEngine* engine) {
    return OpenScriptChoices(engine, true, true);
}

int OpenChoices(NPpu::CEngine* engine) {
    return OpenScriptChoices(engine, false, false);
}

int OpenChoicesWithDefault(NPpu::CEngine* engine) {
    return OpenScriptChoices(engine, true, false);
}

int IsChoiceClosed(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    engine->PushInt(window ? window->IsChoiceClosed() : true);
    return 0;
}

int GetChoice(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IDlgMsgWin* window = map ? map->GetDlgMsgWin() : NULL;
    engine->PushInt(window ? window->GetChoice() : 0);
    return 0;
}

int PauseGame(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->SetPaused(true);
    }
    engine->PushNull();
    return 0;
}

int ResumeGame(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->SetPaused(false);
    }
    engine->PushNull();
    return 0;
}

int IsGamePaused(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->IsPaused());
    } else {
        engine->PushInt(true);
    }
    return 0;
}

int StopGameForHit(NPpu::CEngine* engine) {
    int frames = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->StopForHit(frames);
    }
    engine->PushNull();
    return 0;
}

int IsGameStoppedForHit(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->IsStoppedForHit());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

int EnterEvent(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->EnterEvent();
    }
    engine->PushNull();
    return 0;
}

int ExitEvent(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->ExitEvent();
    }
    engine->PushNull();
    return 0;
}

int IsInEvent(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->IsInEvent());
    } else {
        engine->PushInt(false);
    }
    return 0;
}

// The scripts count the time in seconds
int StartTimer(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int frames;
    int step = -1;
    if (game->FetchArgumentCount() > 1) {
        step = game->PopInt();
    }
    frames = ceil(game->PopFloat() * 60.0f);
    GetGameMap()->StartTimer(frames, step);
    game->PushNull();
    return 0;
}

int IsTimerWorking(NPpu::CEngine* engine) {
    engine->PushInt(GetGameMap()->IsTimerWorking());
    return 0;
}

int AddTimer(NPpu::CEngine* engine) {
    int frames = ceil(engine->PopFloat() * 60.0f);
    GetGameMap()->AddTimer(frames);
    engine->PushNull();
    return 0;
}

int StopTimer(NPpu::CEngine* engine) {
    GetGameMap()->StopTimer();
    engine->PushNull();
    return 0;
}

int GetTimerSeconds(NPpu::CEngine* engine) {
    engine->PushFloat(GetGameMap()->GetTimerFrame() / 60.0f);
    return 0;
}

int GetTimerFrame(NPpu::CEngine* engine) {
    engine->PushInt(GetGameMap()->GetTimerFrame());
    return 0;
}

int ShowBattleRoyalDisplay(NPpu::CEngine* engine) {
    GetGameMap()->GetBattleRoyalDisplay()->Show();
    engine->PushNull();
    return 0;
}

int HideBattleRoyalDisplay(NPpu::CEngine* engine) {
    GetGameMap()->GetBattleRoyalDisplay()->Hide();
    engine->PushNull();
    return 0;
}

int ShowToyList(NPpu::CEngine* engine) {
    s32 kind = engine->PopInt();
    int player = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgPiiList()->Show(player, kind));
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int GetToyListKind(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgPiiList()->GetKind());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int ShowCollection(NPpu::CEngine* engine) {
    engine->PopInt();
    int player = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgCollection()->Show(player));
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int IsCollectionShown(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgCollection()->IsShown());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int ShowInfo(NPpu::CEngine* engine) {
    engine->PopInt();
    int player = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgInfo()->Show(player));
    } else {
        engine->PushInt(0);
    }
    engine->PushNull();
    return 0;
}

int IsInfoShown(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        engine->PushInt(map->GetDlgInfo()->IsShown());
    } else {
        engine->PushInt(0);
    }
    return 0;
}

int ClearInfo(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->GetDlgInfo()->Clear();
    }
    engine->PushNull();
    return 0;
}

int SetInfoTitle(NPpu::CEngine* engine) {
    const wchar_t* title = engine->PopWString();
    int page = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->GetDlgInfo()->SetTitle(page, title);
    }
    engine->PushNull();
    return 0;
}

int SetInfoLine(NPpu::CEngine* engine) {
    std::wstring third(engine->PopWString());
    std::wstring second(engine->PopWString());
    std::wstring first(engine->PopWString());
    int line = engine->PopInt();
    int page = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->GetDlgInfo()->SetLine(page, line, first.c_str(), second.c_str(), third.c_str());
    }
    engine->PushNull();
    return 0;
}

int SetInfoText(NPpu::CEngine* engine) {
    const wchar_t* text = engine->PopWString();
    int line = engine->PopInt();
    int page = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        map->GetDlgInfo()->SetText(page, line, text);
    }
    engine->PushNull();
    return 0;
}

int GetFrameCount(NPpu::CEngine* engine) {
    engine->PushInt(gFrameCount);
    return 0;
}

int ClearTutorial(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    ITutorialMsg* tutorial = map ? map->GetTutorialMsg() : NULL;
    if (tutorial) {
        tutorial->Clear();
    }
    engine->PushNull();
    return 0;
}

int ShowTutorial(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    ITutorialMsg* tutorial = map ? map->GetTutorialMsg() : NULL;
    if (tutorial) {
        tutorial->Show(PopScriptText(engine));
    } else {
        engine->Drop(1);
    }
    engine->PushNull();
    return 0;
}

int CloseTutorial(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    ITutorialMsg* tutorial = map ? map->GetTutorialMsg() : NULL;
    if (tutorial) {
        tutorial->Close();
    }
    engine->PushNull();
    return 0;
}

int LoadGroundAttributes(NPpu::CEngine* engine) {
    const char* name = PopText(engine);
    IGameMap* map = GetActiveGameMap();
    if (map) {
        CDividedGround* ground = DynamicCast<CDividedGround>(map->GetWorld()->GetGround());
        if (ground) {
            ground->LoadAttributes(name, false);
        }
    }
    engine->PushNull();
    return 0;
}

static inline void AddPoppedBalloon(IMsgBalloon* balloon, NPpu::CEngine* engine) {
    const wchar_t* text = PopScriptText(engine);
    float x = engine->PopFloat();
    float z = engine->PopFloat();
    balloon->Add(text, z, x);
}

int AddBalloon(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IMsgBalloon* balloon = map ? map->GetMsgBalloon() : NULL;
    if (balloon) {
        AddPoppedBalloon(balloon, engine);
    }
    engine->PushNull();
    return 0;
}

int RegisterBalloon(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IMsgBalloon* balloon = map ? map->GetMsgBalloon() : NULL;
    const wchar_t* text = PopScriptText(engine);
    float radius = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (balloon) {
        balloon->Register(object, text, radius);
    }
    engine->PushNull();
    return 0;
}

int RegisterWarpZoneBalloon(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IMsgBalloon* balloon = map ? map->GetMsgBalloon() : NULL;
    int value = engine->PopInt();
    float radius = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (balloon) {
        StageID stage;
        *reinterpret_cast<int*>(&stage) = value;
        balloon->RegisterWarpZone(object, radius, stage);
    }
    engine->PushNull();
    return 0;
}

int ShowBalloons(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IMsgBalloon* balloon = map ? map->GetMsgBalloon() : NULL;
    bool isShown = engine->PopInt() != 0;
    if (balloon) {
        balloon->Show(isShown);
    }
    engine->PushNull();
    return 0;
}

int IsBalloonShown(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IMsgBalloon* balloon = map != NULL ? map->GetMsgBalloon() : NULL;
    int index = engine->PopInt();
    bool isShown = false;
    if (balloon != NULL) {
        isShown = balloon->IsShown(index);
    }
    engine->PushInt(isShown);
    return 0;
}

int SetBalloonHeight(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IMsgBalloon* balloon = map != NULL ? map->GetMsgBalloon() : NULL;
    float y = engine->PopFloat();
    BWorldObj* object = static_cast<CPpuEngine*>(engine)->PopWorldObj();
    if (balloon != NULL) {
        balloon->SetOffset(object, nw4r::math::VEC3(0.0f, y, 0.0f));
    }
    engine->PushNull();
    return 0;
}

int ShowEnemyInfo(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IEnemyInfo* info = map ? map->GetEnemyInfo() : NULL;
    int frames = engine->PopInt();
    bool isFlashing = engine->PopInt() != 0;
    std::tr1::shared_ptr<CPiiPersonalData> enemy = static_cast<CPpuEngine*>(engine)->PopToy();
    if (info && enemy) {
        info->Show(enemy, isFlashing, frames);
    }
    engine->PushNull();
    return 0;
}

int HideEnemyInfo(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IEnemyInfo* info = map != NULL ? map->GetEnemyInfo() : NULL;
    if (info != NULL) {
        info->Hide();
    }
    engine->PushNull();
    return 0;
}

int GetComboFramesLeft(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IComboDisplay* combo = map != NULL ? map->GetComboDisplay() : NULL;
    engine->PushInt(combo != NULL ? combo->GetFramesLeft() : 0);
    return 0;
}

int SetComboFramesLeft(NPpu::CEngine* engine) {
    int frames = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    IComboDisplay* combo = map != NULL ? map->GetComboDisplay() : NULL;
    if (combo != NULL) {
        combo->SetFramesLeft(frames);
    }
    engine->PushNull();
    return 0;
}

int GetComboCount(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IComboDisplay* combo = map != NULL ? map->GetComboDisplay() : NULL;
    engine->PushInt(combo != NULL ? combo->GetCount() : 0);
    return 0;
}

int SetComboCount(NPpu::CEngine* engine) {
    int count = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    IComboDisplay* combo = map != NULL ? map->GetComboDisplay() : NULL;
    if (combo != NULL) {
        combo->SetCount(count);
    }
    engine->PushNull();
    return 0;
}

int ShowCombo(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IComboDisplay* combo = map != NULL ? map->GetComboDisplay() : NULL;
    if (combo != NULL) {
        combo->Show();
    }
    engine->PushNull();
    return 0;
}

int ShowMoneyLife(NPpu::CEngine* engine) {
    GetGameMap()->GetMoneyLifeDisplay()->Show();
    engine->PushNull();
    return 0;
}

int HideMoneyLife(NPpu::CEngine* engine) {
    GetGameMap()->GetMoneyLifeDisplay()->Hide();
    engine->PushNull();
    return 0;
}

int SetMoneyLifeForced(NPpu::CEngine* engine) {
    int isForced = engine->PopInt();
    GetGameMap()->GetMoneyLifeDisplay()->SetForced(isForced != 0);
    engine->PushNull();
    return 0;
}

int HideModels(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map != NULL) {
        map->HideModels();
    }
    engine->PushNull();
    return 0;
}

int ShowModels(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map != NULL) {
        map->ShowModels();
    }
    engine->PushNull();
    return 0;
}

int OpenNumericInput(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    INumericInput* input = map ? map->GetNumericInput() : NULL;
    int count = engine->FetchArgumentCount();
    if (input && count <= 1) {
        int player = -1;
        if (count == 1) {
            player = engine->PopInt();
        }
        input->Open(player);
        engine->PushInt(1);
    } else {
        engine->Drop(count);
        engine->PushInt(0);
    }
    return 0;
}

int IsNumericInputClosed(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    INumericInput* input = map ? map->GetNumericInput() : NULL;
    engine->PushInt(input ? input->IsClosed() : true);
    return 0;
}

int IsNumericInputConfirmed(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    INumericInput* input = map ? map->GetNumericInput() : NULL;
    engine->PushInt(input ? input->IsConfirmed() : true);
    return 0;
}

int GetNumericInputText(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    INumericInput* input = map ? map->GetNumericInput() : NULL;
    const wchar_t* text = engine->AllocWString(input ? input->GetText().c_str() : L"");
    engine->PushWString(text);
    return 0;
}

int SetEnemyCount(NPpu::CEngine* engine) {
    int count = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    IBattleRoyalDisplay* display = map ? map->GetBattleRoyalDisplay() : NULL;
    if (display) {
        display->SetEnemyCount(count);
    }
    engine->PushNull();
    return 0;
}

int RemoveEnemyFromCount(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IBattleRoyalDisplay* display = map ? map->GetBattleRoyalDisplay() : NULL;
    if (display) {
        display->RemoveEnemy();
    }
    engine->PushNull();
    return 0;
}

int GetEnemyCount(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    IBattleRoyalDisplay* display = map ? map->GetBattleRoyalDisplay() : NULL;
    engine->PushInt(display ? display->GetEnemyCount() : 0);
    return 0;
}

int ShowPostEffect(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    IGameMap* map = GetActiveGameMap();
    if (map) {
        IPostEffect* effect = map->GetPostEffect();
        if (effect) {
            effect->Show(id);
        }
    }
    engine->PushNull();
    return 0;
}

int HidePostEffect(NPpu::CEngine* engine) {
    IGameMap* map = GetActiveGameMap();
    if (map) {
        IPostEffect* effect = map->GetPostEffect();
        if (effect) {
            effect->Hide();
        }
    }
    engine->PushNull();
    return 0;
}

int GetMoney(NPpu::CEngine* engine) {
    engine->PushInt(IGameSession::GetInstance()->GetMoney());
    return 0;
}

int SetMoney(NPpu::CEngine* engine) {
    int money = engine->PopInt();
    IGameSession::GetInstance()->SetMoney(money);
    engine->PushNull();
    return 0;
}

int AddMoney(NPpu::CEngine* engine) {
    int money = engine->PopInt();
    IGameSession::GetInstance()->AddMoney(money);
    engine->PushNull();
    return 0;
}

int GetTicketSpecies(NPpu::CEngine* engine) {
    engine->PushInt(GetSaveSlot(-1)->data_.ticketSpecies);
    return 0;
}

int GetTicketForm(NPpu::CEngine* engine) {
    engine->PushInt(GetSaveSlot(-1)->data_.ticketForm);
    return 0;
}

int SetTicket(NPpu::CEngine* engine) {
    u8 form = engine->PopInt();
    u16 species = engine->PopInt();
    GetSaveSlot(-1)->data_.ticketSpecies = species;
    GetSaveSlot(-1)->data_.ticketForm = form;
    engine->PushNull();
    return 0;
}

int GoToMap(NPpu::CEngine* engine) {
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    IGameSession::GetInstance()->RequestMapChange(index, 0, 0);
    engine->PushNull();
    return 0;
}

int GoToMapWithFade(NPpu::CEngine* engine) {
    int frames = engine->PopInt();
    int type = engine->PopInt();
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    IGameSession::GetInstance()->RequestMapChange(index, type, frames);
    engine->PushNull();
    return 0;
}

int SetScriptFlag(NPpu::CEngine* engine) {
    SetGameFlag(engine->PopInt(), 1);
    engine->PushNull();
    return 0;
}

int ClearScriptFlag(NPpu::CEngine* engine) {
    SetGameFlag(engine->PopInt(), 0);
    engine->PushNull();
    return 0;
}

int SetScriptFlagValue(NPpu::CEngine* engine) {
    int value = engine->PopInt();
    int flag = engine->PopInt();
    SetGameFlag(flag, value != 0);
    engine->PushNull();
    return 0;
}

int IsScriptFlagSet(NPpu::CEngine* engine) {
    engine->PushInt(IsGameFlagSet(engine->PopInt()));
    return 0;
}

int StartScriptFadeOut(NPpu::CEngine* engine) {
    IGameSession::GetInstance()->StartFadeOut();
    engine->PushNull();
    return 0;
}

int IsScriptMapChangeFinished(NPpu::CEngine* engine) {
    engine->PushInt(IGameSession::GetInstance()->IsMapChangeFinished());
    return 0;
}

int GetRank(NPpu::CEngine* engine) {
    engine->PushInt(GetSaveSlot(-1)->data_.rank);
    return 0;
}

int GetCollectionLevel(NPpu::CEngine* engine) {
    engine->PushInt(GetSaveSlot(-1)->data_.collectionLevel);
    return 0;
}

int SetRank(NPpu::CEngine* engine) {
    s8 rank = engine->PopInt();
    GetSaveSlot(-1)->data_.rank = rank;
    engine->PushNull();
    return 0;
}

int SetCollectionLevel(NPpu::CEngine* engine) {
    s8 level = engine->PopInt();
    GetSaveSlot(-1)->data_.collectionLevel = level;
    engine->PushNull();
    return 0;
}

int GetStatisticValue(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    engine->PushInt(IGameSession::GetInstance()->GetStatistic()->Get(id));
    return 0;
}

int SetStatisticValue(NPpu::CEngine* engine) {
    int value = engine->PopInt();
    int id = engine->PopInt();
    IGameSession::GetInstance()->GetStatistic()->Set(id, value);
    engine->PushNull();
    return 0;
}

int AddStatisticValue(NPpu::CEngine* engine) {
    int value = engine->PopInt();
    int id = engine->PopInt();
    IGameSession::GetInstance()->GetStatistic()->Add(id, value);
    engine->PushNull();
    return 0;
}

int SetStatisticMaximum(NPpu::CEngine* engine) {
    int value = engine->PopInt();
    int id = engine->PopInt();
    IGameSession::GetInstance()->GetStatistic()->SetMaximum(id, value);
    engine->PushNull();
    return 0;
}

int IsAttackUsed(NPpu::CEngine* engine) {
    int attack = engine->PopInt();
    engine->PushInt(IGameSession::GetInstance()->GetStatistic()->IsMoveUsed(attack));
    return 0;
}

int SetAttackUsed(NPpu::CEngine* engine) {
    int isUsed = engine->PopInt();
    int attack = engine->PopInt();
    IGameSession::GetInstance()->GetStatistic()->SetMoveUsed(attack, isUsed != 0);
    engine->PushNull();
    return 0;
}

int GetUsedAttackCount(NPpu::CEngine* engine) {
    engine->PushInt(IGameSession::GetInstance()->GetStatistic()->GetUsedMoveCount());
    return 0;
}

static inline SavedMap& GetSavedMap(const MapIndex& index) {
    int mode = index.mode;
    int area = index.area;
    int stage = index.stage;
    return GetSaveSlot(-1)->data_.maps[mode][area][stage][index.map];
}

int HasMapFlags(NPpu::CEngine* engine) {
    int flags = engine->PopInt();
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    engine->PushInt(GetSavedMap(index).HasFlags(flags));
    return 0;
}

int SetMapFlags(NPpu::CEngine* engine) {
    int flags = engine->PopInt();
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    GetSavedMap(index).SetFlags(flags);
    engine->PushNull();
    return 0;
}

int GetStageMapCount(NPpu::CEngine* engine) {
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    engine->PushInt(IGameSession::GetInstance()->GetStageDesc(index)->maps.size());
    return 0;
}

// A stage is complete when its last map is
int IsStageCleared(NPpu::CEngine* engine) {
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    index.map = IGameSession::GetInstance()->GetStageDesc(index)->maps.size() - 1;
    int stage;
    int area;
    int mode;
    mode = index.mode;
    area = index.area;
    stage = index.stage;
    engine->PushInt(GetSaveSlot(-1)->data_.maps[mode][area][stage][index.map].HasFlags(2));
    return 0;
}

int GetBattleRoyalBestTime(NPpu::CEngine* engine) {
    int area = engine->PopInt();
    int mode = engine->PopInt();
    std::tr1::shared_ptr<CBattleRoyalData> data = IGameSession::GetInstance()->GetBattleRoyalBox()->GetData(mode, area);
    engine->PushFloat(data->GetBestTime());
    return 0;
}

int GetPlaySeconds(NPpu::CEngine* engine) {
    engine->PushFloat(IGameSession::GetInstance()->GetPlaySeconds());
    return 0;
}

int GetOwnerID(NPpu::CEngine* engine) {
    engine->PushInt(IGameSession::GetInstance()->GetOwnerInfo()->GetID());
    return 0;
}

int GetMostDefeatedSpecies(NPpu::CEngine* engine) {
    int count;
    NPpu::CValue* values = engine->PopArray(&count);
    std::vector<u16> species = IGameSession::GetInstance()->GetCollectionBox()->GetSpeciesByDefeatCount();
    for (unsigned int i = 0; i < count; ++i) {
        if (species.size() <= i) {
            values[i].SetInt(0);
        } else {
            values[i].SetInt(species[i]);
        }
    }
    engine->PushInt(species.size());
    return 0;
}

int GetExtraBattleRoyalRound(NPpu::CEngine* engine) {
    engine->PushInt(GetSaveSlot(-1)->data_.extraBattleRoyalRound);
    return 0;
}

int SetExtraBattleRoyalRound(NPpu::CEngine* engine) {
    s8 round = engine->PopInt();
    GetSaveSlot(-1)->data_.extraBattleRoyalRound = round;
    engine->PushNull();
    return 0;
}

int GetExtraBattleRoyalMaxRound(NPpu::CEngine* engine) {
    engine->PushInt(GetSaveSlot(-1)->data_.extraBattleRoyalMaxRound);
    return 0;
}

int SetExtraBattleRoyalMaxRound(NPpu::CEngine* engine) {
    s8 round = engine->PopInt();
    GetSaveSlot(-1)->data_.extraBattleRoyalMaxRound = round;
    engine->PushNull();
    return 0;
}

int IsInFirstBattleRoyal(NPpu::CEngine* engine) {
    engine->PushInt(IsFirstBattleRoyalMap(GetGameMap()->GetMapDesc().index));
    return 0;
}

int GetStageClearCount(NPpu::CEngine* engine) {
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    int map = IGameSession::GetInstance()->GetStageDesc(index)->maps.size() - 1;
    int count = GetSaveSlot(-1)->data_.maps[index.mode][index.area][index.stage][map].GetClearCount();
    engine->PushInt(Clamp(count, 0, 999));
    return 0;
}

#pragma push
#pragma opt_common_subs off
int AddMapClear(NPpu::CEngine* engine) {
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    GetSaveSlot(-1)->data_.maps[index.mode][index.area][index.stage][index.map].AddClear();
    engine->PushNull();
    return 0;
}
#pragma pop

// The next four did something only while the game was in development
int GetDebugRareFlag(NPpu::CEngine* engine) {
    engine->PushInt(0);
    return 0;
}

int GetDebugSpecies(NPpu::CEngine* engine) {
    engine->PushInt(0);
    return 0;
}

int GetDebugSex(NPpu::CEngine* engine) {
    engine->PushInt(2);
    return 0;
}

int SetDebugStage(NPpu::CEngine* engine) {
    engine->PopInt();
    engine->PopInt();
    engine->PopInt();
    engine->PushNull();
    return 0;
}

int GetStageIDMode(NPpu::CEngine* engine) {
    StageID stage;
    stage.value = engine->PopInt();
    engine->PushInt(stage.mode);
    return 0;
}

int GetStageIDArea(NPpu::CEngine* engine) {
    StageID stage;
    stage.value = engine->PopInt();
    engine->PushInt(stage.area);
    return 0;
}

int GetStageIDStage(NPpu::CEngine* engine) {
    StageID stage;
    stage.value = engine->PopInt();
    engine->PushInt(stage.stage);
    return 0;
}

int MakeStageID(NPpu::CEngine* engine) {
    int stage = engine->PopInt();
    int area = engine->PopInt();
    int mode = engine->PopInt();
    StageID id = {};
    id.mode = mode;
    id.area = area;
    id.stage = stage;
    engine->PushInt(id.value);
    return 0;
}

int GetLives(NPpu::CEngine* engine) {
    engine->PushInt(GetGameStage()->GetLives());
    return 0;
}

int SetLives(NPpu::CEngine* engine) {
    int lives = engine->PopInt();
    GetGameStage()->SetLives(lives);
    engine->PushNull();
    return 0;
}

int ChangeStageMap(NPpu::CEngine* engine) {
    MapIndex index;
    *reinterpret_cast<int*>(&index) = engine->PopInt();
    GetGameStage()->ChangeMap(index);
    engine->PushNull();
    return 0;
}

int PlayBackgroundSound(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    GetGameStage()->PlayBackgroundSound(id);
    engine->PushNull();
    return 0;
}

int StopBackgroundSound(NPpu::CEngine* engine) {
    GetGameStage()->StopBackgroundSound();
    engine->PushNull();
    return 0;
}

int NewGround(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    int count = game->FetchArgumentCount();
    BWorldObj* parent = NULL;
    if (count >= 2) {
        parent = game->PopWorldObj();
    }
    const char* scriptName = NULL;
    if (count >= 1) {
        NPpu::CValue value;
        game->Pop(value);
        if (value.IsString()) {
            scriptName = game->ToString(value);
        }
    }
    std::tr1::shared_ptr<CSimpleGround> ground;
    ground.reset(new CSimpleGround(CSimpleGround::TYPE));
    ground->SwapRegister(game->GetRegister());
    ground->Load(false);
    if (parent) {
        ground->SetParent(parent->shared_from_this());
    }
    if (game->GetWorld()->AddGround(ground)) {
        if (scriptName) {
            ground->LoadScript(scriptName, 0, std::tr1::shared_ptr<CPpuEnv>());
        }
        game->PushInt(ground->GetID());
    } else {
        game->PushInt(0);
    }
    return 0;
}

int LoadGroundModel(NPpu::CEngine* engine) {
    const char* name = PopText(engine);
    CSimpleGround* ground = DynamicCast<CSimpleGround>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (ground) {
        ground->LoadModel(name, false);
    }
    engine->PushNull();
    return 0;
}
