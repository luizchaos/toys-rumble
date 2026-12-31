#ifndef GAME_SCRIPT_CPPUENV_H
#define GAME_SCRIPT_CPPUENV_H

#include <map>
#include <memory>
#include <string>

#include "game/io/CFileData.h"
#include "game/io/l10n_files.h"
#include "game/script/CPpuEngine.h"
#include "game/script/NPpuVM.h"

// The engine counts the references to its objects. While there is one, the object keeps a pointer to itself.
template <typename T> struct SelfKeeper {
    SelfKeeper() : count(0) {}
    ~SelfKeeper() {}

    int count;
    std::tr1::shared_ptr<T> self;
};

class CPpuCode;

class CPpuEnv : public NPpu::CEnvironment, public std::tr1::enable_shared_from_this<CPpuEnv> {
public:
    typedef std::map<std::string, std::tr1::shared_ptr<CPpuCode> > CodeMap;

    CPpuEnv(int globalCount, const NPpu::NativeFunction* functions, u32 functionCount);
    virtual ~CPpuEnv();

    virtual void AddReference() {
        if (keeper_.count == 0) {
            keeper_.self = shared_from_this();
        }
        ++keeper_.count;
    }
    virtual void RemoveReference() {
        if (--keeper_.count == 0) {
            std::tr1::shared_ptr<CPpuEnv> self = keeper_.self;
            keeper_.self.reset();
            self.reset();
        }
    }

    void ForgetCodes() { codes_.clear(); }

private:
    friend std::tr1::shared_ptr<NPpu::CCode> LoadScriptCode(NPpu::CEnvironment* base, const char* name, int background);

    SelfKeeper<CPpuEnv> keeper_;
    bool isLoading_;
    CodeMap codes_; // By name
};

// The code of a script, in the memory of its file
class CPpuCode : public NPpu::CCode, public std::tr1::enable_shared_from_this<CPpuCode> {
public:
    CPpuCode() : keeper_() {}

    virtual void AddReference() {
        if (keeper_.count == 0) {
            keeper_.self = shared_from_this();
        }
        ++keeper_.count;
    }
    virtual void RemoveReference() {
        if (--keeper_.count == 0) {
            std::tr1::shared_ptr<CPpuCode> self = keeper_.self;
            keeper_.self.reset();
            self.reset();
        }
    }

    bool Load(const char* name, int background) {
        std::tr1::shared_ptr<CFileData> file = LoadLocalizedFile((std::string("script.arc/") + name).c_str(), 0,
                                                                 background, CPpuEngine::GetScriptFolder());
        if (!file || !file->IsLoaded()) {
            return false;
        }
        file_ = file;
        name_ = name;
        return NPpu::CCode::Load(name_.c_str(), static_cast<const Header*>(file_->GetData()), file_->GetSize(), 0, 0);
    }

private:
    SelfKeeper<CPpuCode> keeper_;
    std::tr1::shared_ptr<CFileData> file_;
    std::string name_;
};

// The environment of a game, with all the functions of the game
std::tr1::shared_ptr<CPpuEnv> CreateScriptEnvironment();

#endif
