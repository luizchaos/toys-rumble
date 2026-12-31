#include "game/script/CPpuEngine.h"

#include <algorithm>
#include <string.h>

#include "game/core/CFiber.h"
#include "game/io/CFileData.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEnv.h"
#include "game/session/IGameSession.h"
#include "game/toys/CPii.h"
#include "game/toys/COyaInfo.h"
#include "game/toys/CPiiPersonalData.h"
#include "game/world/BWorld.h"
#include "game/world/BWorldObj.h"
#include "game/world/IGameMap.h"
#include "nw4r/g3d.h"

std::tr1::shared_ptr<NPpu::CCode> LoadScriptCode(NPpu::CEnvironment* environment, const char* name, int background);

std::tr1::weak_ptr<CPpuEnv> CPpuEngine::sDefaultEnvironment;
MapIndex CPpuEngine::sDefaultDescIndex;
std::tr1::shared_ptr<std::string> CPpuEngine::sScriptFolder; // NULL for the main one

static bool sAreTemporaryIDsReady;

static void InitTemporaryIDs() {
    if (!sAreTemporaryIDsReady) {
        sAreTemporaryIDsReady = true;
        NPpu::CEngine::SetNextID(CPpuEngine::FIRST_TEMPORARY_ID);
    }
}

CPpuEngine::CPpuEngine() : flags_(0), owner_(NULL), descIndex_(sDefaultDescIndex), lastToyID_(0) {}

CPpuEngine::~CPpuEngine() {}

#pragma push
#pragma scheduling off
BWorld* CPpuEngine::GetWorld() const {
    if (owner_) {
        return owner_->GetWorld();
    }
    return GetGameMap()->GetWorld();
}
#pragma pop

NPpu::CEnvironment* CPpuEngine::GetEnvironment() const {
    return NPpu::CEngine::GetEnvironment();
}

void CPpuEngine::SetDefaultEnvironment(const std::tr1::shared_ptr<CPpuEnv>& environment) {
    sDefaultEnvironment = environment;
}

void CPpuEngine::SetDescIndex(const MapIndex& index) {
    descIndex_ = index;
}

void CPpuEngine::SetDefaultDescIndex(const MapIndex& index) {
    sDefaultDescIndex = index;
}

std::tr1::shared_ptr<CFileData> CPpuEngine::LoadFile(const char* path, bool background) {
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path, 0, background);
    if (!file || !file->IsLoaded()) {
        return std::tr1::shared_ptr<CFileData>();
    }
    files_.insert(file);
    return file;
}

bool CPpuEngine::LoadPlaces(const char* path, const char* animationName, const char* prefix, bool background) {
    std::tr1::shared_ptr<CFileData> file = LoadResourceFile(path, 0, background);
    if (!file || !file->IsLoaded()) {
        return false;
    }
    const nw4r::g3d::ResAnmChr animation = nw4r::g3d::ResFile(file->GetData()).GetResAnmChr(animationName);
    if (!animation.IsValid()) {
        return false;
    }

    size_t prefixLength = strlen(prefix);
    u32 nodeCount = animation.GetNodeCount();
    std::vector<nw4r::math::MTX34> places;
    places.reserve(nodeCount);
    for (u32 i = 0; i < nodeCount; i++) {
        const nw4r::g3d::ResAnmChrNodeData& node = *animation.GetNodeAnm(i);
        if (strncmp(reinterpret_cast<const char*>(node.nameOffset + reinterpret_cast<u32>(&node)), prefix,
                    prefixLength) == 0) {
            nw4r::g3d::ChrAnmResult result;
            animation.GetAnmResult(&result, i, 0.0f);
            nw4r::math::MTX34 place;
            result.GetMtx(&place);
            places.push_back(place);
        }
    }
    places_.swap(places);
    return true;
}

void CPpuEngine::SetToy(std::tr1::shared_ptr<CPiiPersonalData> toy) {
    toy_ = toy;
}

void CPpuEngine::FinishInit() {
    flags_ |= FLAG_INIT_FINISHED;
}

const char* CPpuEngine::GetScriptFolder() {
    if (sScriptFolder) {
        return sScriptFolder->c_str();
    }
    return "5:";
}

std::tr1::shared_ptr<CFileData> CPpuEngine::LoadScriptFile(const char* name, int background) {
    std::tr1::shared_ptr<CFileData> file =
        LoadOptionalLocalizedFile((std::string("script.arc/") + name).c_str(), 0, background, GetScriptFolder());
    if (file && file->IsLoaded()) {
        return file;
    }
    return std::tr1::shared_ptr<CFileData>();
}

bool CPpuEngine::Load(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    std::tr1::shared_ptr<CPpuEnv> used(environment ? environment : sDefaultEnvironment.lock());
    if (!used) {
        return false;
    }
    std::tr1::shared_ptr<NPpu::CCode> code = LoadScriptCode(used.get(), name, mode);
    if (!code) {
        return false;
    }
    descIndex_ = sDefaultDescIndex;
    Init(code.get(), used.get(), 64, 32, 8);
    return true;
}

bool CPpuEngine::Load(BWorldObj* owner, const char* name, int mode,
                      const std::tr1::shared_ptr<CPpuEnv>& environment) {
    SetID(owner->GetID());
    if (!Load(name, mode, environment)) {
        return false;
    }
    owner_ = owner;
    NPpu::CValue self;
    self.bits_ = owner->GetID();
    self.type_ = NPpu::CValue::TYPE_INT;
    SetThis(self);
    Calc();
    return true;
}

bool CPpuEngine::Execute(const char* path, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    InitTemporaryIDs();
    if (!Load(path, mode, environment)) {
        return false;
    }
    while (true) {
        Calc();
        switch (GetState()) {
        case STATE_EMPTY:
        case STATE_STOPPED:
        case STATE_FAILED:
            return false;
        case STATE_WAITING:
            if (mode == 1) {
                CFiber::Yield();
            }
            break;
        case STATE_FINISHED:
            return true;
        }
    }
}

// Before the end of the init part, the script does not wait. At the end, its object leaves the world.
void CPpuEngine::Calc() {
    if (GetState() == STATE_EMPTY) {
        return;
    }
    while (true) {
        switch (Run()) {
        case STATE_WAITING:
            if (flags_ & FLAG_INIT_FINISHED) {
                return;
            }
            break;
        case STATE_EMPTY:
        case STATE_STOPPED:
        case STATE_FINISHED:
        case STATE_FAILED:
            if (owner_ != NULL) {
                std::tr1::shared_ptr<BWorldObj> owner(owner_->shared_from_this());
                BWorld* world = owner_->GetWorld();
                if (world != NULL) {
                    world->Remove(owner);
                }
                owner_ = NULL;
            }
            return;
        }
    }
}

BWorldObj* CPpuEngine::PopWorldObj() {
    u32 id = PopInt();
    if (id & 0x80000000) {
        return NULL;
    }
    if (owner_ != NULL && id == owner_->GetID()) {
        return owner_;
    }
    return GetWorld()->GetObject(id);
}

CEffect* CPpuEngine::PopEffect() {
    u32 id = PopInt();
    return GetWorld()->GetEffect(id);
}

const PiiSpeciesData* CPpuEngine::PopSpeciesData() {
    int address = PopInt();
    if (address == 0) {
        return NULL;
    }
    return reinterpret_cast<const PiiSpeciesData*>(address);
}

// The value is the ID of a toy when it is negative, or the object of a toy
std::tr1::shared_ptr<CPiiPersonalData> CPpuEngine::PopToy() {
    int id = GetIntArgument(0);
    if (id == lastToyID_) {
        Drop(1);
        return lastToy_.lock();
    }
    std::tr1::shared_ptr<CPiiPersonalData> toy;
    if (id & 0x80000000) {
        Drop(1);
        toy = IGameSession::GetInstance()->GetOwnerInfo()->Find(id & 0x7FFFFFFF);
    } else {
        CPii* object = DynamicCast<CPii>(PopWorldObj());
        if (object) {
            toy = object->GetData();
        }
    }
    lastToyID_ = id;
    lastToy_ = toy;
    return toy;
}

u32 CPpuEngine::GetObjectType(int argument) {
    NPpu::CValue value;
    GetArgument(argument, value);
    u32 id = value.ToInt();
    if (id != 0) {
        BWorldObj* object = GetWorld()->GetObject(id);
        if (object != NULL) {
            return object->GetType();
        }
    }
    return 0;
}

// The position is 0 for the first one, -1 for the last one, or the function that comes after
int CPpuEngine::AddCallback(int message, int function, int position) {
    if (message < 0) {
        return 0;
    }
    if (function == 0) {
        return 0;
    }
    CallbackList& functions = callbacks_[message];
    if (position == 0) {
        functions.push_front(function);
    } else if (position == -1) {
        functions.push_back(function);
    } else {
        CallbackList::iterator it;
        for (it = functions.begin(); it != functions.end(); ++it) {
            if (position == *it) {
                break;
            }
        }
        functions.insert(it, function);
    }
    return 1;
}

int CPpuEngine::RemoveCallback(int message, int function) {
    if (message < 0) {
        return 0;
    }
    CallbackMap::iterator entry = callbacks_.find(message);
    if (entry == callbacks_.end()) {
        return 0;
    }
    if (function == 0) {
        callbacks_.erase(entry);
        return 1;
    }
    CallbackList& functions = entry->second;
    for (CallbackList::iterator it = functions.begin(); it != functions.end(); ++it) {
        if (function == *it) {
            functions.erase(it);
            if (functions.empty()) {
                callbacks_.erase(entry);
            }
            return 1;
        }
    }
    return 0;
}

bool CPpuEngine::HasCallback(int message) const {
    CallbackMap& callbacks = const_cast<CallbackMap&>(callbacks_);
    return callbacks.find(message) != callbacks.end();
}

// Returns true when the other functions must not receive the message
static inline bool CallFunction(CPpuEngine& engine, int function, const CPpuEngine::Message& message) {
    NPpu::CValue arguments[3];
    arguments[0].SetInt(message.sender);
    arguments[1].SetInt(message.id);
    arguments[2] = message.argument;
    NPpu::CValue result;
    engine.Call(&result, function, 3, arguments);
    return result.ToInt() != 0;
}

// The functions can change the list, so this uses a copy
int CPpuEngine::SendMessage(const Message& message) {
    CallbackMap::iterator entry = callbacks_.find(message.id);
    if (entry == callbacks_.end()) {
        return 0;
    }
    CallbackList& functions = entry->second;
    if (functions.size() == 1) {
        CallFunction(*this, functions.front(), message);
    } else if (functions.size() < 16) {
        int copies[16];
        std::copy(functions.begin(), functions.end(), copies);
        for (u32 i = 0; i < functions.size(); i++) {
            if (CallFunction(*this, copies[i], message)) {
                break;
            }
        }
    } else {
        std::vector<int> copies(functions.begin(), functions.end());
        for (std::vector<int>::iterator function = copies.begin(); function != copies.end(); ++function) {
            if (CallFunction(*this, *function, message)) {
                break;
            }
        }
    }
    return 1;
}

bool RunScript(const char* name, int mode, const std::tr1::shared_ptr<CPpuEnv>& environment) {
    std::tr1::shared_ptr<CPpuEngine> engine(new CPpuEngine);
    return engine->Execute(name, mode, environment);
}
