#ifndef GAME_WORLD_IGAMEMAP_H
#define GAME_WORLD_IGAMEMAP_H

#include "game/core/ICalcDraw.h"
#include <memory>
#include <stddef.h>

class BWorld;
class CPpuEnv;
class IBattleRoyalDisplay;
class IComboDisplay;
class IDlg;
class IDlgCollection;
class IDlgInfo;
class IDlgMsgWin;
class IDlgPiiList;
class IDlgPiiSelector;
class IEnemyInfo;
class ILayoutManager;
class IMiniMap;
class IMoneyLifeDisplay;
class IMsgBalloon;
class INoticeDisplay;
class INumericInput;
class IPauseMenu;
class IPostEffect;
class ITutorialMsg;
class IWorldObjStatDisplay;
struct MapDesc;

// The map where the player is. Each kind of map has only some of the parts.
class IGameMap : public ICalcDraw, public std::tr1::enable_shared_from_this<IGameMap> {
public:
    struct Param {
        Param() : mapDesc(NULL) {}

        MapDesc* mapDesc;
        std::tr1::shared_ptr<CPpuEnv> environment;
    };

    virtual ~IGameMap() {}

    virtual void RunAction() = 0;
    virtual const MapDesc& GetMapDesc() const = 0;
    virtual BWorld* GetWorld() const = 0;

    virtual IWorldObjStatDisplay* GetWorldObjStatDisplay() { return NULL; }
    virtual IMiniMap* GetMiniMap() { return NULL; }
    virtual IDlgPiiSelector* GetDlgPiiSelector() { return NULL; }
    virtual IDlgPiiList* GetDlgPiiList() { return NULL; }
    virtual IDlgCollection* GetDlgCollection() { return NULL; }
    virtual IDlgInfo* GetDlgInfo() { return NULL; }
    virtual IDlgMsgWin* GetDlgMsgWin() { return NULL; }
    virtual INoticeDisplay* GetNoticeDisplay() { return NULL; }
    virtual IMoneyLifeDisplay* GetMoneyLifeDisplay() { return NULL; }
    virtual IBattleRoyalDisplay* GetBattleRoyalDisplay() { return NULL; }
    virtual IComboDisplay* GetComboDisplay() { return NULL; }
    virtual ILayoutManager* GetLayoutManager() { return NULL; }
    virtual IPauseMenu* GetPauseMenu() { return NULL; }
    virtual ITutorialMsg* GetTutorialMsg() { return NULL; }
    virtual IMsgBalloon* GetMsgBalloon() { return NULL; }
    virtual IEnemyInfo* GetEnemyInfo() { return NULL; }
    virtual INumericInput* GetNumericInput() { return NULL; }
    virtual IPostEffect* GetPostEffect() { return NULL; }

    virtual IDlg* GetOpenDialog() { return NULL; }
    virtual bool AddDialog(std::tr1::shared_ptr<IDlg>) { return false; }
    virtual void RemoveDialog(const std::tr1::shared_ptr<IDlg>&) {}

    virtual void SetPaused(bool) {}
    virtual bool IsPaused() { return false; }
    virtual void StopForHit(int) {} // For some frames, when an attack hits
    virtual bool IsStoppedForHit() { return false; }
    virtual void EnterEvent() {}
    virtual void ExitEvent() {}
    virtual bool IsInEvent() { return false; }

    virtual void StartTimer(int, int) {}
    virtual void AddTimer(int) {}
    virtual void StopTimer() {}
    virtual bool IsTimerWorking() { return false; }
    virtual int GetTimerFrame() { return 0; }

    virtual void HideModels() {}
    virtual void ShowModels() {}

    static std::tr1::shared_ptr<IGameMap> Create(const Param& param);
};

IGameMap* GetGameMap();
IGameMap* GetActiveGameMap(); // NULL when there is no stage

#endif
