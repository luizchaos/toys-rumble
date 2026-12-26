#include "game/ui/IBattleRoyalDisplay.h"

#include "game/io/l10n_files.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/text/Message.h"
#include "game/ui/CDisplayPhaseCtrl.h"
#include "game/ui/CLayout.h"
#include "game/world/IGameMap.h"
#include <algorithm>

namespace {

enum Messages {
    MESSAGE_TIME_LEFT = 0x600EE,
    MESSAGE_ENEMIES_LEFT = 0x600EF,
    MESSAGE_TITLE = 0x600F0,
};

const int FRAMES_PER_SECOND = 60;

class CBattleRoyalDisplay : public IBattleRoyalDisplay {
public:
    CBattleRoyalDisplay() : timePhase_(NULL), enemyPhase_(NULL), enemyCount_(0), isTimeAdded_(false) {}

    virtual void OnTimeAdded();
    virtual void Calc();
    virtual void Draw();
    virtual void Show();
    virtual void Hide();
    virtual void SetEnemyCount(int count);
    virtual void RemoveEnemy();
    virtual int GetEnemyCount();

    void Load(const std::tr1::shared_ptr<FontMap>& fonts, bool background) {
        layout_.Load(gCommonLayoutPaths, "battleroyal", fonts, background);
        layout_.SetText("ato_c", GetMessageOrEmpty(MESSAGE_TIME_LEFT));
        layout_.SetText("hiki_c", GetMessageOrEmpty(MESSAGE_ENEMIES_LEFT));
        layout_.SetText("title", GetMessageOrEmpty(MESSAGE_TITLE));
        timePhase_.SetTarget(&layout_, "TIME");
        enemyPhase_.SetTarget(&layout_, "ENEMY");
    }

private:
    CLayout layout_;
    CDisplayPhaseCtrl timePhase_;
    CDisplayPhaseCtrl enemyPhase_;
    int enemyCount_;
    bool isTimeAdded_;
};

inline int CBattleRoyalDisplay::GetEnemyCount() {
    return enemyCount_;
}

inline void CBattleRoyalDisplay::RemoveEnemy() {
    if (enemyCount_ > 0) {
        --enemyCount_;
    }
}

inline void CBattleRoyalDisplay::SetEnemyCount(int count) {
    enemyCount_ = count;
}

inline void CBattleRoyalDisplay::Hide() {
    timePhase_.Hide();
    enemyPhase_.Hide();
}

inline void CBattleRoyalDisplay::Show() {
    timePhase_.Show();
    enemyPhase_.Show();
}

inline void CBattleRoyalDisplay::Draw() {
    if (timePhase_.IsVisible() || enemyPhase_.IsVisible()) {
        layout_.Draw();
    }
}

inline void CBattleRoyalDisplay::Calc() {
    timePhase_.Calc();
    enemyPhase_.Calc();

    int seconds = GetGameMap()->GetTimerFrame() / FRAMES_PER_SECOND;
    seconds = std::max(0, seconds);
    layout_.SetText("time", FormatString(L"%d", seconds).c_str());
    layout_.SetText("count", FormatString(L"%d", enemyCount_).c_str());

    // The hand of the clock turns once per second
    float length = layout_.GetMotionLength("loop");
    float frame = FRAMES_PER_SECOND - GetGameMap()->GetTimerFrame() % FRAMES_PER_SECOND;
    layout_.PlayMotion("loop", "ROTATE_ANM", length * (frame / FRAMES_PER_SECOND), 1.0f);

    u32 isVisible = timePhase_.IsActive();
    if (isVisible == true && isTimeAdded_) {
        isTimeAdded_ = false;
        layout_.PlayMotion("get", "TIME", 0.0f, 1.0f);
        layout_.PlayMotionNext("loop", "TIME", 0.0f, 1.0f);
    }

    layout_.Calc();
}

inline void CBattleRoyalDisplay::OnTimeAdded() {
    isTimeAdded_ = true;
}

} // namespace

std::tr1::shared_ptr<IBattleRoyalDisplay> IBattleRoyalDisplay::Create(bool background) {
    std::tr1::shared_ptr<CBattleRoyalDisplay> display(new CBattleRoyalDisplay);
    CBattleRoyalDisplay* object = display.get();
    object->Load(GetDefaultFonts(), background);
    return display;
}
