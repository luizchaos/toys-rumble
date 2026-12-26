// Before the strings, for the order of the functions
#include "game/core/CFiber.h"

#include "game/ui/INumericInput.h"

#include "game/audio/Sound.h"
#include "game/core/Math.h"
#include "game/input/Controllers.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Message.h"
#include "game/ui/BUILayout.h"
#include "game/ui/CUIManager.h"
#include "game/world/IGameMap.h"

enum {
    ROW_COUNT = 5,
    COLUMN_COUNT = 4,
    MAX_LENGTH = 8,
};

enum Key {
    KEY_NONE,
    KEY_FIRST_DIGIT,
    KEY_START, // The digit 1
    KEY_DELETE = 11,
    KEY_CONFIRM,
    KEY_CANCEL,
};

enum {
    MESSAGE_CONFIRM = 0x600F1,
    MESSAGE_CANCEL = 0x600F2,
};

enum {
    SOUND_KEY = 9,
    SOUND_MOVE = 84,
    SOUND_CANCEL = 90,
};

static const int sKeys[ROW_COUNT][COLUMN_COUNT] = {
    {2, 3, 4, KEY_DELETE},
    {5, 6, 7, KEY_NONE},
    {8, 9, 10, KEY_NONE},
    {KEY_NONE, KEY_FIRST_DIGIT, KEY_NONE, KEY_NONE},
    {KEY_CANCEL, KEY_NONE, KEY_CONFIRM, KEY_NONE},
};

static const char* sKeyPanes[] = {
    NULL,
    "W_CPkey_10",
    "W_CPkey_00",
    "W_CPkey_01",
    "W_CPkey_02",
    "W_CPkey_03",
    "W_CPkey_04",
    "W_CPkey_05",
    "W_CPkey_06",
    "W_CPkey_07",
    "W_CPkey_08",
    "W_CPkey_DELETE",
    "P_BT_confirm",
    "P_BT_cancel",
};

class CNumericInput : public INumericInput {
public:
    CNumericInput()
        : manager_(new CUIManager), background_(new BUILayout), keys_(new BUILayout), box_(new BUILayout),
          isConfirmed_(false), isOpen_(false), player_(-1) {}

    virtual void Calc() {
        fiber_.Resume();
        manager_->Calc();
    }
    virtual void Draw() {
        if (isOpen_) {
            manager_->Draw();
        }
    }
    virtual void Open(int player) {
        player_ = player;
        isOpen_ = true;
    }
    virtual bool IsClosed() const { return !isOpen_; }
    virtual bool IsConfirmed() const { return isConfirmed_; }
    virtual std::wstring GetText() const { return text_; }
    virtual void Run();

    void Load(bool background);

private:
    // Shows the text and puts the cursor after it
    void UpdateText() {
        CLayout* layout = box_->GetLayout();
        layout->SetText("T_2l_TextBox", text_.c_str());
        nw4r::lyt::TextBox* textBox = static_cast<nw4r::lyt::TextBox*>(layout->FindPane("T_2l_TextBox"));
        nw4r::ut::Rect rect;
        if (text_.size()) {
            rect = textBox->GetTextDrawRect();
        } else {
            rect.right = textBox->GetPaneRect().left;
        }
        nw4r::lyt::Pane* cursor = layout->FindPane("Cursor");
        nw4r::math::VEC3 position = cursor->GetTranslate();
        position.x = rect.right;
        cursor->SetTranslate(position);
    }

    std::tr1::shared_ptr<CUIManager> manager_;
    std::tr1::shared_ptr<BUILayout> background_;
    std::tr1::shared_ptr<BUILayout> keys_;
    std::tr1::shared_ptr<BUILayout> box_;
    std::wstring text_;
    CFiber fiber_;
    bool isConfirmed_;
    bool isOpen_;
    int player_;
};

inline void CNumericInput::Run() {
    CFiber::YieldReady();
    while (true) {
        while (!isOpen_) {
            CFiber::Yield();
        }
        isConfirmed_ = false;
        text_.clear();
        IGameMap* map = GetGameMap();
        if (map) {
            map->SetPaused(true);
        }

        int focused = KEY_NONE;
        int key = KEY_START;
        int column;
        int row;
        for (row = 0; row < ROW_COUNT; ++row) {
            for (column = 0; column < COLUMN_COUNT; ++column) {
                if (sKeys[row][column] == key) {
                    goto foundStart;
                }
            }
        }
foundStart:
        UpdateText();
        box_->GetLayout()->PlayMotion("blink", "Cursor", 0.0f, 1.0f);

        while (true) {
            if (focused != key) {
                if (focused) {
                    keys_->GetLayout()->EnqueueMotion("Focus-OUT", sKeyPanes[focused], 0.0f, 1.0f);
                    PlaySE(SOUND_MOVE);
                }
                focused = key;
                if (focused) {
                    keys_->GetLayout()->EnqueueMotion("Focus-IN", sKeyPanes[focused], 0.0f, 1.0f);
                }
            }

            IUIInput* input = Controllers::GetMenuInput();
            if (player_ >= 0) {
                input = IGameSession::GetInstance()->GetPlayer(player_)->GetController();
            }
            bool isConnected = input && input->IsConnected();
            u32 buttons = isConnected ? input->GetPressed() : 0;
            if (buttons & BUTTON_DIRECTIONS) {
                int step = 0;
                if (buttons & BUTTON_LEFT) {
                    step = COLUMN_COUNT - 1;
                }
                if (buttons & BUTTON_RIGHT) {
                    step = 1;
                }
                if (buttons & BUTTON_UP) {
                    --row;
                }
                if (buttons & BUTTON_DOWN) {
                    ++row;
                }
                row = Clamp(row, 0, ROW_COUNT - 1);
                // Goes over the places without a key
                while (true) {
                    column = (column + step) % COLUMN_COUNT;
                    key = sKeys[row][column];
                    if (key) {
                        break;
                    }
                    if (!step) {
                        step = -1;
                        if (focused != KEY_DELETE) {
                            step = 1;
                        }
                    }
                }
            }

            if (buttons & BUTTON_1) {
                PlaySE(SOUND_CANCEL);
                if (text_.size()) {
                    text_.resize(text_.size() - 1);
                    UpdateText();
                } else {
                    key = KEY_CANCEL;
                    for (row = 0; row < ROW_COUNT; ++row) {
                        for (column = 0; column < COLUMN_COUNT; ++column) {
                            if (sKeys[row][column] == key) {
                                goto foundCancel;
                            }
                        }
                    }
                }
foundCancel:
                keys_->GetLayout()->PlayMotion("Pushed", sKeyPanes[KEY_DELETE], 0.0f, 1.0f);
                if (focused != KEY_DELETE) {
                    keys_->GetLayout()->PlayMotionNext("Focus-OUT", sKeyPanes[KEY_DELETE], 0.0f, 1.0f);
                }
            } else if (buttons & BUTTON_2) {
                switch (focused) {
                case KEY_CONFIRM:
                case KEY_CANCEL:
                    isConfirmed_ = focused == KEY_CONFIRM && text_.size() != 0;
                    if (isConfirmed_) {
                        PlaySE(SOUND_KEY);
                    } else {
                        PlaySE(SOUND_CANCEL);
                    }
                    goto close;
                case KEY_DELETE:
                    PlaySE(SOUND_CANCEL);
                    if (text_.size()) {
                        text_.resize(text_.size() - 1);
                    }
                    break;
                default:
                    if (text_.size() < MAX_LENGTH) {
                        PlaySE(SOUND_KEY);
                        text_ += static_cast<wchar_t>(focused + L'0' - KEY_FIRST_DIGIT);
                        if (text_.size() == MAX_LENGTH) {
                            key = KEY_CONFIRM;
                            for (row = 0; row < ROW_COUNT; ++row) {
                                for (column = 0; column < COLUMN_COUNT; ++column) {
                                    if (sKeys[row][column] == key) {
                                        goto foundConfirm;
                                    }
                                }
                            }
                        }
                    } else {
                        PlaySE(SOUND_CANCEL);
                    }
                    break;
                }
foundConfirm:
                UpdateText();
                keys_->GetLayout()->PlayMotion("Pushed", sKeyPanes[focused], 0.0f, 1.0f);
            } else if (buttons & BUTTON_A) {
                key = KEY_CANCEL;
                for (row = 0; row < ROW_COUNT; ++row) {
                    for (column = 0; column < COLUMN_COUNT; ++column) {
                        if (sKeys[row][column] == key) {
                            goto foundBack;
                        }
                    }
                }
            }
foundBack:
            CFiber::Yield();
        }

close:
        keys_->GetLayout()->PlayMotion("Focus-OUT", sKeyPanes[focused], 0.0f, 1.0f)->Wait();
        isOpen_ = false;
        if (map) {
            map->SetPaused(true);
        }
    }
}

inline void CNumericInput::Load(bool background) {
    const char* const* paths = gCommonLayoutPaths;
    std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
    background_->Load(paths, "fs_VK_bg_a", fonts, background);
    manager_->AddChild(background_);
    keys_->Load(paths, "fs_VK_cellPhone_a", fonts, background);
    keys_->SetText("T_BT_confirm", GetMessageOrEmpty(MESSAGE_CONFIRM));
    keys_->SetText("T_BT_cancel", GetMessageOrEmpty(MESSAGE_CANCEL));
    keys_->GetLayout()->SetDepthCompare(GX_LEQUAL);
    manager_->AddChild(keys_);
    box_->Load(paths, "fs_VK_textBox_b", fonts, background);
    manager_->AddChild(box_);
    fiber_.Start(std::tr1::bind(&CNumericInput::Run, this), 0x8000);
}

std::tr1::shared_ptr<INumericInput> INumericInput::Create(bool background) {
    std::tr1::shared_ptr<CNumericInput> input(new CNumericInput);
    input->Load(background);
    return input;
}
