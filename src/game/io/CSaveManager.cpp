#include "game/io/ISaveManager.h"
#include "game/core/CFiber.h"
#include "game/core/NResetMgr.h"
#include "game/input/CControllerComposition.h"
#include "game/input/Controllers.h"
#include "game/io/SaveData.h"
#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/CLayout.h"
#include "game/ui/IDlgMsgWin.h"
#include "game/ui/NErrMsg.h"
#include <functional>
#include <memory>
#include <queue>

#pragma dont_inline on

namespace {

class CSaveManager : public ISaveManager {
public:
    CSaveManager() { sInstance = this; }
    virtual ~CSaveManager() { sInstance = NULL; }

    virtual void Calc();
    virtual void Draw();
    virtual void Load();
    virtual void RequestSave();
    virtual void RequestSaveWithoutBackup();
    virtual void RequestCommit();
    virtual bool IsIdle();
    virtual void RequestDelete();

    static CSaveManager* sInstance;

private:
    enum WorkType {
        WORK_LOAD = 1,
        WORK_SAVE,
        WORK_SAVE_WITHOUT_BACKUP,
        WORK_COMMIT,
        WORK_DELETE,
    };
    enum {
        MESSAGE_RESTORED = 0x10021,
        MESSAGE_ASK_DELETE = 0x1001C,
        MESSAGE_CANNOT_START = 0x1001B,
    };

    void Run(WorkType type);
    void Wait();
    void Start(WorkType type);
    void Request(WorkType type);

    std::tr1::shared_ptr<CFiber> fiber_;
    std::tr1::shared_ptr<CLayout> layout_; // Appears while the game saves
    std::queue<WorkType> requests_;        // The ones that came while the fiber was busy
    std::tr1::shared_ptr<IDlgMsgWin> msgWin_;
};

CSaveManager* CSaveManager::sInstance;

void CSaveManager::Run(WorkType type) {
    NResetMgr::CDisable disable;
    CFiber::YieldReady();

    for (;;) {
        bool showsLayout = type != WORK_LOAD && type != WORK_SAVE_WITHOUT_BACKUP && type != WORK_COMMIT;

        if (showsLayout) {
            std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
            layout_.reset(new CLayout);
            layout_->Load(gCommonLayoutPaths, "saving", fonts, 1);
            layout_->PlayMotion("begin")->Wait();
            layout_->PlayMotionNext("loop");
        }

        switch (type) {
        case WORK_LOAD: {
            if (!CheckSaveSpace()) {
                break;
            }
            int result = ::Load(false);
            if (result == LOAD_OK) {
                break;
            }

            msgWin_ = IDlgMsgWin::Create(false, true);
            std::vector<IController*> controllers;
            controllers.push_back(Controllers::Get(IController::TYPE_WII_REMOTE, 0));
            Controllers::GetActive()->SetControllers(controllers);

            if (::Load(true) != LOAD_OK) {
                if (result == LOAD_NO_FILE) {
                    break;
                }
                msgWin_->SetDefaultAnswer(false);
                const wchar_t* text =
                    GetMessageOrEmpty(MESSAGE_ASK_DELETE, L"セーブデータが こわれているため\nゲームを はじめることが できません。\n"
                                                          L"こわれたファイルを\nさくじょしても よろしいですか？");
                msgWin_->Ask(text);
                if (msgWin_->GetAnswer()) {
                    DeleteSaveFiles();
                    break;
                }
                NErrMsg::Show(GetMessageOrEmpty(MESSAGE_CANNOT_START,
                                                L"セーブデータが こわれているため\nゲームを はじめることが できません。\n"
                                                L"Wiiメニューの セーブデータがめんで\nファイルを さくじょしてください。"),
                              NErrMsg::EXIT_MENU);
                break;
            } else {
                ::Save(2);
                msgWin_->ShowMessage(GetMessageOrEmpty(
                    MESSAGE_RESTORED, L"セーブデータが こわれていたため\nひとつまえの セーブデータに\nまきもどりました\n"));
            }
            break;
        }
        case WORK_SAVE:
        case WORK_SAVE_WITHOUT_BACKUP:
        case WORK_COMMIT:
            switch (type) {
            case WORK_SAVE:
                ::Save(0);
                break;
            case WORK_SAVE_WITHOUT_BACKUP:
                ::Save(3);
                break;
            case WORK_COMMIT:
                ::Save(4);
                break;
            }
            break;
        case WORK_DELETE:
            DeleteSaveFiles();
            break;
        }

        if (showsLayout) {
            layout_->PlayMotionNext("end")->Wait();
            layout_.reset();
        }

        if (requests_.empty()) {
            break;
        }
        type = requests_.front();
        requests_.pop();
    }
}

void CSaveManager::Wait() {
    while (fiber_ && !fiber_->IsFinished()) {
        CFiber::Yield();
    }
}

void CSaveManager::Start(WorkType type) {
    fiber_.reset(new CFiber("CSaveManager", std::tr1::bind(&CSaveManager::Run, this, type), 0x8000));
}

void CSaveManager::Load() {
    Wait();
    Start(WORK_LOAD);
    Wait();
}

void CSaveManager::Request(WorkType type) {
    if (fiber_ && !fiber_->IsFinished()) {
        requests_.push(type);
    } else {
        Start(type);
    }
}

void CSaveManager::RequestSave() {
    Request(WORK_SAVE);
}

void CSaveManager::RequestSaveWithoutBackup() {
    Request(WORK_SAVE_WITHOUT_BACKUP);
}

void CSaveManager::RequestCommit() {
    Request(WORK_COMMIT);
}

bool CSaveManager::IsIdle() {
    return !fiber_ || fiber_->IsFinished();
}

void CSaveManager::RequestDelete() {
    Request(WORK_DELETE);
}

void CSaveManager::Calc() {
    if (fiber_) {
        fiber_->Resume();
    }
    if (layout_) {
        layout_->Calc();
    }
    if (msgWin_) {
        msgWin_->Calc();
    }
}

void CSaveManager::Draw() {
    if (layout_) {
        layout_->Draw();
    }
    if (msgWin_) {
        msgWin_->Draw();
    }
}

} // namespace

std::tr1::shared_ptr<ISaveManager> ISaveManager::Create() {
    return std::tr1::shared_ptr<ISaveManager>(new CSaveManager);
}

ISaveManager* ISaveManager::GetInstance() {
    return CSaveManager::sInstance;
}
