// The functions that the scripts use for the items and the passwords
#include <memory>
#include <string.h>
#include <string>
#include <vector>
#include <wchar.h>

#include "game/io/SaveData.h"
#include "game/script/CPpuEngine.h"
#include "game/script/CPpuEnv.h"
#include "game/script/ScriptArguments.h"
#include "game/text/Format.h"
#include "game/world/BWorld.h"
#include "game/world/CFacility.h"
#include "game/world/CItem.h"
#include "game/world/CWarpZone.h"
#include "revolution/net.h"

int LoadGroundModel(NPpu::CEngine* engine);

int AddItem(NPpu::CEngine* engine, std::tr1::shared_ptr<CItem> newItem) {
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
    std::tr1::shared_ptr<CItem> item = newItem;
    item->SwapRegister(game->GetRegister());
    item->Load(false);
    if (parent != NULL) {
        item->SetParent(parent->shared_from_this());
    }
    if (game->GetWorld()->Add(item)) {
        if (scriptName != NULL) {
            item->LoadScript(scriptName, 0, std::tr1::shared_ptr<CPpuEnv>());
        }
        game->PushInt(item->GetID());
    } else {
        game->PushInt(0);
    }
    return 0;
}

int NewItem(NPpu::CEngine* engine) {
    std::tr1::shared_ptr<CItem> item(new CItem(CItem::TYPE));
    return AddItem(engine, item);
}

int NewWarpZone(NPpu::CEngine* engine) {
    std::tr1::shared_ptr<CItem> warpZone(new CWarpZone(CWarpZone::TYPE));
    return AddItem(engine, warpZone);
}

int NewFacility(NPpu::CEngine* engine) {
    std::tr1::shared_ptr<CItem> facility(new CFacility(CFacility::TYPE));
    return AddItem(engine, facility);
}

int LoadItemModel(NPpu::CEngine* engine) {
    NPpu::CValue value;
    engine->Pop(value);
    const char* name = engine->ToString(value);
    CItem* item = DynamicCast<CItem>(static_cast<CPpuEngine*>(engine)->PopWorldObj());
    if (item != NULL) {
        item->LoadModel(name, false);
    }
    engine->PushInt(0);
    return 0;
}

int LoadObjectModel(NPpu::CEngine* engine) {
    if (static_cast<CPpuEngine*>(engine)->GetObjectType(1) & CItem::TYPE) {
        return LoadItemModel(engine);
    }
    return LoadGroundModel(engine);
}

int IsPasswordUsed(NPpu::CEngine* engine) {
    NPpu::CValue value;
    engine->Pop(value);
    int password = wtoi(engine->ToWString(value));
    bool isUsed = false;
    for (std::vector<UsedPassword>::iterator it = GetSaveSlot(-1)->passwords_.begin();
         it != GetSaveSlot(-1)->passwords_.end(); ++it) {
        if (password == it->data_.password) {
            isUsed = true;
            break;
        }
    }
    engine->PushInt(isUsed);
    return 0;
}

int AddUsedPassword(NPpu::CEngine* engine) {
    UsedPassword password;
    NPpu::CValue value;
    engine->Pop(value);
    password.data_.password = wtoi(engine->ToWString(value));
    GetSaveSlot(-1)->passwords_.push_back(password);
    engine->PushInt(0);
    return 0;
}

// The scripts do not have the special passwords, only the digests of their digests
int IsPasswordEqual(NPpu::CEngine* engine) {
    u32 expected[5];
    expected[4] = engine->PopInt();
    expected[3] = engine->PopInt();
    expected[2] = engine->PopInt();
    expected[1] = engine->PopInt();
    expected[0] = engine->PopInt();
    std::string text = FormatString("%08d", engine->PopInt());
    char digits[8];
    memcpy(digits, text.c_str(), 8);
    u8 digest[20];
    NETSHA1Context context;
    NETSHA1Init(&context);
    NETSHA1Update(&context, digits, 8);
    NETSHA1GetDigest(&context, digest);
    NETSHA1Context secondContext;
    NETSHA1Init(&secondContext);
    NETSHA1Update(&secondContext, digest, 20);
    NETSHA1GetDigest(&secondContext, digest);
    engine->PushInt(memcmp(digest, expected, 20) == 0);
    return 0;
}
