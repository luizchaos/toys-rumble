// The functions that the scripts use for the layouts
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"
#include "game/script/ScriptArguments.h"
#include "game/text/Font.h"
#include "game/ui/CColorBtnTagProc.h"
#include "game/ui/CLayout.h"
#include "game/ui/ILayoutManager.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldLightSet.h"
#include "game/world/IGameMap.h"
#include "revolution/enc.h"

enum MotionStart {
    MOTION_PLAY,
    MOTION_PLAY_NEXT,
    MOTION_ENQUEUE,
};

int StartLayoutMotion(NPpu::CEngine* engine, int start) {
    int count = engine->FetchArgumentCount();
    float speed = 1.0f;
    if (count > 4) {
        speed = engine->PopFloat();
    }
    float frame = 0.0f;
    if (count > 3) {
        frame = engine->PopFloat();
    }
    const char* paneName = NULL;
    if (count > 2) {
        NPpu::CValue value;
        engine->Pop(value);
        if (value.type_ != NPpu::Slice::TYPE_REFERENCE || value.ToReference() != NULL) {
            paneName = engine->ToString(value);
        }
    }
    const char* name = PopText(engine);
    int id = engine->PopInt();
    std::tr1::shared_ptr<CLayout> layout = GetGameMap()->GetLayoutManager()->Get(id);
    if (layout) {
        nw4r::lyt::Pane* pane = NULL;
        if (paneName) {
            pane = layout->FindPane(paneName);
        }
        switch (start) {
            case MOTION_PLAY:
                layout->PlayMotion(name, pane, frame, speed);
                break;
            case MOTION_PLAY_NEXT:
                layout->PlayMotionNext(name, pane, frame, speed);
                break;
            case MOTION_ENQUEUE:
                layout->EnqueueMotion(name, pane, frame, speed);
                break;
        }
        engine->PushInt(1);
    } else {
        engine->PushNull();
    }
    return 0;
}

int NewLayout(NPpu::CEngine* engine) {
    const char* name = PopText(engine);
    const char* path = PopText(engine);
    std::tr1::shared_ptr<CLayout> layout(new CLayout);
    const char* const* paths;
    std::tr1::shared_ptr<FileList> files = LoadLocalizedFiles(&paths, path, 0, false, NULL);
    layout->Load(paths, name, GetDefaultFonts(), false);
    engine->PushInt(GetGameMap()->GetLayoutManager()->Add(layout));
    return 0;
}

int DeleteLayout(NPpu::CEngine* engine) {
    int id = engine->PopInt();
    engine->PushInt(GetGameMap()->GetLayoutManager()->Remove(id));
    return 0;
}

int PlayLayoutMotion(NPpu::CEngine* engine) {
    return StartLayoutMotion(engine, MOTION_PLAY);
}

int PlayNextLayoutMotion(NPpu::CEngine* engine) {
    return StartLayoutMotion(engine, MOTION_PLAY_NEXT);
}

int EnqueueLayoutMotion(NPpu::CEngine* engine) {
    return StartLayoutMotion(engine, MOTION_ENQUEUE);
}

int SetLayoutText(NPpu::CEngine* engine) {
    NPpu::CValue text;
    engine->Pop(text);
    const char* paneName = PopText(engine);
    int id = engine->PopInt();
    std::tr1::shared_ptr<CLayout> layout = GetGameMap()->GetLayoutManager()->Get(id);
    if (layout) {
        if (text.IsString()) {
            const char* narrow = engine->ToString(text);
            s32 length;
            ENCConvertStringSjisToUnicode(NULL, &length, reinterpret_cast<const u8*>(narrow), NULL);
            wchar_t wide[length + 1];
            wide[length] = L'\0';
            ENCConvertStringSjisToUnicode(reinterpret_cast<u16*>(wide), &length, reinterpret_cast<const u8*>(narrow),
                                          NULL);
            CColorBtnTagProc::Attach(layout->SetText(paneName, wide));
        } else {
            CColorBtnTagProc::Attach(
                layout->SetText(paneName, text.IsWString() ? engine->ToWString(text) : L"???"));
        }
        engine->PushInt(1);
    } else {
        engine->PushNull();
    }
    return 0;
}

int SetLayoutVisible(NPpu::CEngine* engine) {
    bool isVisible = engine->PopInt() != 0;
    const char* paneName = PopText(engine);
    int id = engine->PopInt();
    std::tr1::shared_ptr<CLayout> layout = GetGameMap()->GetLayoutManager()->Get(id);
    if (layout) {
        layout->SetVisible(paneName, isVisible);
    }
    engine->PushNull();
    return 0;
}

int GetLayoutMotionLength(NPpu::CEngine* engine) {
    const char* name = PopText(engine);
    int id = engine->PopInt();
    std::tr1::shared_ptr<CLayout> layout = GetGameMap()->GetLayoutManager()->Get(id);
    engine->PushInt(layout ? layout->GetMotionLength(name) : 0);
    return 0;
}

int NewLightSet(NPpu::CEngine* engine) {
    CPpuEngine* game = static_cast<CPpuEngine*>(engine);
    std::tr1::shared_ptr<BWorldLightSet> lights(new BWorldLightSet(BWorldLightSet::TYPE));
    lights->SwapRegister(game->GetRegister());
    BWorld* world = game->GetWorld();
    if (world->Add(lights)) {
        game->PushInt(lights->GetID());
    } else {
        game->PushNull();
    }
    return 0;
}
