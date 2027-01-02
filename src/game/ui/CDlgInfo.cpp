#include "game/ui/IDlgInfo.h"

#include <algorithm>
#include <functional>
#include <math.h>
#include <string>
#include <vector>

#include "game/audio/Sound.h"
#include "game/core/CFiber.h"
#include "game/input/IController.h"
#include "game/io/l10n_files.h"
#include "game/session/CPlayer.h"
#include "game/session/IGameSession.h"
#include "game/text/Font.h"
#include "game/text/Format.h"
#include "game/ui/CLayout.h"
#include "game/ui/CUIList.h"
#include "game/ui/CUIManager.h"
#include "game/ui/IUIListItem.h"
#include "game/ui/PaneRect.h"
#include "game/world/IGameMap.h"

// The original has the address of each text here, and not only one address for all of them
#pragma pool_data off

namespace {

enum {
    SOUND_SCROLL = 22,
    SOUND_CLOSE = 90,
};

// The columns of a line
enum Column {
    COLUMN_CAPTION,
    COLUMN_COLON,
    COLUMN_VALUE,
    COLUMN_UNIT,
    COLUMN_COUNT,
};

const char* sColumnPanes[COLUMN_COUNT] = {"CAPTION", "COLON", "VALUE", "UNIT"};

// A line has columns, or only a text
struct Line {
    std::wstring caption;
    std::wstring value;
    std::wstring unit;
    std::wstring text;

    bool HasColumns() const { return caption.size() != 0 && value.size() != 0; }
    void GetContents(bool& hasText, bool& hasColumns) const {
        hasText = text.size() != 0;
        hasColumns = !hasText && HasColumns();
    }
};

struct Page {
    std::wstring title;
    std::vector<Line> lines;
};

inline float GetTextWidth(nw4r::lyt::TextBox* textBox) {
    return ceil(static_cast<double>(textBox->GetTextDrawRect().GetWidth()));
}

typedef std::vector<std::tr1::shared_ptr<Page> > Pages;

// The layouts of the lines. All the pages share them, since only one page is visible.
class CDlgInfoItemLine {
public:
    CDlgInfoItemLine() : isAttached_(false) {}

    void Load(bool background) {
        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        const char* const* paths = gCommonLayoutPaths;
        CLayout page;
        page.Load(paths, "info_list_item", fonts, background);
        unsigned int count = 0;
        while (page.FindPane(FormatString("LINE%d", count).c_str())) {
            count++;
        }
        lines_.resize(count);
        for (unsigned int i = 0; i < count; i++) {
            std::tr1::shared_ptr<CLayout> line(new CLayout);
            line->Load(paths, "info_list_item_line", fonts, background);
            line->SetVisible(false);
            lines_[i] = line;
            for (int column = 0; column < COLUMN_COUNT; column++) {
                columns_[column] = GetPaneRect(line->FindPane(sColumnPanes[column]));
            }
        }
    }

    void Calc() {
        for (unsigned int i = 0; i < lines_.size(); i++) {
            lines_[i]->Calc();
        }
    }

    void Draw() {
        for (unsigned int i = 0; i < lines_.size(); i++) {
            lines_[i]->Draw();
        }
    }

private:
    bool isAttached_;
    std::vector<std::tr1::shared_ptr<CLayout> > lines_;
    PaneRect columns_[COLUMN_COUNT]; // As the designer of the layout made them

public:
    virtual void Update(CLayout* layout, const Page& page) {
        if (!isAttached_) {
            isAttached_ = true;
            for (unsigned int i = 0; i < lines_.size(); i++) {
                layout->AttachLayout(FormatString("LINE%d", i).c_str(), lines_[i].get());
            }
        }

        layout->SetText("TITLE", page.title.c_str());
        unsigned int i;
        unsigned int count = std::min(lines_.size(), page.lines.size());
        float widths[COLUMN_COUNT] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (i = 0; i < count; i++) {
            std::tr1::shared_ptr<CLayout> layout = lines_[i];
            const Line& line = page.lines[i];
            bool hasText;
            bool hasColumns;
            line.GetContents(hasText, hasColumns);
            layout->SetVisible("CAPTION", hasColumns);
            layout->SetVisible("COLON", hasColumns);
            layout->SetVisible("VALUE", hasColumns);
            layout->SetVisible("UNIT", hasColumns);
            layout->SetVisible("TEXT", hasText);
            if (hasText) {
                layout->SetText("TEXT", line.text.c_str());
            } else {
                const wchar_t* texts[COLUMN_COUNT] = {line.caption.c_str(), NULL, line.value.c_str(),
                                                      line.unit.c_str()};
                for (int column = 0; column < COLUMN_COUNT; column++) {
                    if (column != COLUMN_COLON) {
                        nw4r::lyt::TextBox* textBox = layout->SetText(sColumnPanes[column], texts[column]);
                        // Enough for the text to not need another line
                        PaneRect rect = GetPaneRect(textBox);
                        rect.right = rect.left + 1024.0f;
                        SetPaneRect(textBox, rect);
                        float width = GetTextWidth(textBox);
                        widths[column] = std::max(width, widths[column]);
                    }
                }
            }
            layout->SetVisible(true);
        }
        for (; i < lines_.size(); i++) {
            lines_[i]->SetVisible(false);
        }

        // Puts the columns of all the lines in the center, with the spaces of the designer between them
        float gaps[COLUMN_COUNT - 1];
        gaps[0] = columns_[1].left - columns_[0].right;
        gaps[1] = columns_[2].left - columns_[1].right;
        gaps[2] = columns_[3].left - columns_[2].right;
        widths[COLUMN_COLON] = columns_[COLUMN_COLON].GetWidth();
        PaneRect columns[COLUMN_COUNT];
        float width = widths[0] + gaps[0] + widths[1] + gaps[1] + widths[2] + gaps[2] + widths[3];
        columns[0] = columns_[0];
        columns[0].left = -width / 2.0f;
        columns[0].right = columns[0].left + widths[0];
        for (int column = 1; column < COLUMN_COUNT; column++) {
            columns[column] = columns_[column];
            columns[column].left = columns[column - 1].right + gaps[column - 1];
            columns[column].right = columns[column].left + widths[column];
        }
        for (i = 0; i < count; i++) {
            std::tr1::shared_ptr<CLayout> layout = lines_[i];
            for (int column = 0; column < COLUMN_COUNT; column++) {
                SetPaneRect(layout->FindPane(sColumnPanes[column]), columns[column]);
            }
        }
    }
};

// Each item of the list is a page
class CDlgInfoItem : public IUIListItem {
public:
    CDlgInfoItem(std::tr1::shared_ptr<CDlgInfoItemLine> lines, const Page& page) : lines_(lines), page_(page) {}

    virtual bool IsSelectable() const { return true; }
    virtual void Update(CUIList* list, CLayout* layout) { lines_->Update(layout, page_); }

private:
    std::tr1::shared_ptr<CDlgInfoItemLine> lines_;
    Page page_;
};

// What exists only while the dialog is open
class CDlgInfoImpl {
public:
    enum Request {
        REQUEST_NONE,
        REQUEST_CLOSE,
    };

    explicit CDlgInfoImpl(int player)
        : player_(player), request_(REQUEST_NONE), manager_(new CUIManager), root_(new BUILayout), list_(new CUIList) {
    }

    void Load(const Pages& pages) {
        std::tr1::shared_ptr<FontMap> fonts = GetDefaultFonts();
        const char* const* paths = gCommonLayoutPaths;
        root_->Load(paths, "info_root", fonts, false);
        list_->Load(paths, "info_list", fonts, false);
        manager_->AddChild(root_);
        root_->AttachChild("INFO_LIST", list_);
        list_->SetScrollMode(CUIList::SCROLL_PAGES);
        list_->GetScrollCallbacks().Add(std::tr1::bind(&CDlgInfoImpl::OnScroll, this, std::tr1::placeholders::_1));
        lines_.reset(new CDlgInfoItemLine);
        lines_->Load(false);
        manager_->SetFocus(list_.get());
        for (Pages::const_iterator it = pages.begin(); it != pages.end(); ++it) {
            const std::tr1::shared_ptr<Page>& page = *it;
            std::tr1::shared_ptr<CDlgInfoItem> item(new CDlgInfoItem(lines_, *page));
            list_->GetItems().push_back(item);
        }
        list_->Update();
        fiber_.Start(std::tr1::bind(&CDlgInfoImpl::Run, this), 0x8000);
    }

    void OnScroll(BUI*) { PlaySE(SOUND_SCROLL); }

    void Run() {
        CFiber::YieldReady();
        root_->GetLayout()->PlayMotion("begin")->Wait();
        request_ = REQUEST_NONE;
        while (true) {
            IController* controller = IGameSession::GetInstance()->GetPlayer(player_)->GetController();
            if (controller != NULL && (controller->GetPressed() & (BUTTON_1 | BUTTON_2))) {
                request_ = REQUEST_CLOSE;
            } else {
                manager_->SendInput(controller);
            }
            int request = request_;
            request_ = REQUEST_NONE;
            if (request == REQUEST_CLOSE) {
                break;
            }
            CFiber::Yield();
        }
        PlaySE(SOUND_CLOSE);
        root_->GetLayout()->PlayMotion("end")->Wait();
    }

    void Close() { request_ = REQUEST_CLOSE; }
    bool IsFinished() const { return fiber_.IsFinished(); }

    void Calc() {
        manager_->Calc();
        lines_->Calc();
        fiber_.Resume();
    }

    void Draw() {
        manager_->Draw();
        lines_->Draw();
    }

private:
    int player_;
    int request_;
    std::tr1::shared_ptr<CUIManager> manager_;
    std::tr1::shared_ptr<BUILayout> root_;
    std::tr1::shared_ptr<CUIList> list_;
    std::tr1::shared_ptr<CDlgInfoItemLine> lines_;
    CFiber fiber_;
};

class CDlgInfo : public IDlgInfo, public std::tr1::enable_shared_from_this<CDlgInfo> {
public:
    CDlgInfo() {}

    virtual bool Close() {
        if (impl_) {
            impl_->Close();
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
            impl_.reset(new CDlgInfoImpl(player));
            Load();
        }
        return true;
    }

    virtual void Calc() {
        if (impl_) {
            impl_->Calc();
            if (impl_->IsFinished()) {
                impl_.reset();
                GetGameMap()->RemoveDialog(shared_from_this());
            }
        }
    }

    virtual void Draw() {
        if (impl_) {
            impl_->Draw();
        }
    }

    // Also gives back the memory
    virtual void Clear() { std::vector<std::tr1::shared_ptr<Page> >().swap(pages_); }

    virtual void SetTitle(int page, const wchar_t* title) { GetPage(page)->title = title; }

    virtual void SetLine(int page, unsigned int line, const wchar_t* caption, const wchar_t* value,
                         const wchar_t* unit) {
        Line& target = GetLine(page, line);
        target.caption = caption;
        target.value = value;
        target.unit = unit;
        target.text.clear();
    }

    virtual void SetText(int page, unsigned int line, const wchar_t* text) { GetLine(page, line).text = text; }

private:
    void Load() { impl_->Load(pages_); }

    // These add what does not exist yet
    Line& GetLine(int page, unsigned int line) {
        std::tr1::shared_ptr<Page> target = GetPage(page);
        if (target->lines.size() <= line) {
            target->lines.resize(line + 1);
        }
        return target->lines[line];
    }
    std::tr1::shared_ptr<Page> GetPage(int page) {
        if (pages_.size() <= page) {
            pages_.resize(page + 1);
        }
        if (!pages_[page]) {
            pages_[page].reset(new Page);
        }
        return pages_[page];
    }

    std::tr1::shared_ptr<CDlgInfoImpl> impl_;
    Pages pages_;
};

} // namespace

std::tr1::shared_ptr<IDlgInfo> IDlgInfo::Create(bool) {
    return std::tr1::shared_ptr<CDlgInfo>(new CDlgInfo);
}

#include "game/ui/Callbacks.h"
