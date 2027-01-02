#ifndef GAME_SCRIPT_NPPUVM_H
#define GAME_SCRIPT_NPPUVM_H

#include <map>
#include <set>
#include <string>

#include "types.h"

// The virtual machine that runs the scripts of the game
namespace NPpu {

class Slice {
public:
    // The texts of the scripts are in tables of the engine, and the texts of the game are pointers
    enum Type {
        TYPE_INT = 0,
        TYPE_FLOAT = 1,
        TYPE_STRING = 2,
        TYPE_STRING_POINTER = 3,
        TYPE_REFERENCE = 4,
        TYPE_FUNCTION = 5,
        TYPE_WSTRING = 6,
        TYPE_WSTRING_POINTER = 7,
    };

    bool IsString() const { return type_ == TYPE_STRING || type_ == TYPE_STRING_POINTER; }
    bool IsWString() const { return type_ == TYPE_WSTRING || type_ == TYPE_WSTRING_POINTER; }

    int ToInt() const;
    float ToFloat() const;
    Slice* ToReference() const;

    bool IsInt() const { return type_ == TYPE_INT || type_ == TYPE_FUNCTION; }
    bool IsReference() const { return type_ == TYPE_REFERENCE; }
    bool IsFloat() const;
    bool IsNull() const;
    bool ToBool() const;

    // The bits as they are, without a look at the type
    float AsFloat() const { return *reinterpret_cast<const float*>(&bits_); }
    const char* AsString() const { return reinterpret_cast<const char*>(bits_); }
    const wchar_t* AsWString() const { return reinterpret_cast<const wchar_t*>(bits_); }
    Slice* AsReference() const { return reinterpret_cast<Slice*>(bits_); }

    void SetReference(Slice* target);
    void Increment();
    void Decrement();
    void SetString(u32 index) {
        type_ = TYPE_STRING;
        bits_ = index;
    }
    void SetWString(u32 index) {
        type_ = TYPE_WSTRING;
        bits_ = index;
    }
    void SetFunction(int position) {
        type_ = TYPE_FUNCTION;
        bits_ = position;
    }
    void SetInt(int value) {
        type_ = TYPE_INT;
        bits_ = value;
    }
    void SetFloat(float value) {
        type_ = TYPE_FLOAT;
        *reinterpret_cast<float*>(&bits_) = value;
    }
    void SetStringPointer(const char* text) {
        type_ = TYPE_STRING_POINTER;
        bits_ = reinterpret_cast<int>(text);
    }
    void SetWStringPointer(const wchar_t* text) {
        type_ = TYPE_WSTRING_POINTER;
        bits_ = reinterpret_cast<int>(text);
    }

    int type_;
    int bits_;
};

typedef Slice CValue;

class CEngine;

// A compiled script
class CCode {
private:
    friend class CEngine;

    const char* name_;
    int stackSize_;
    int codeSize_;
    int stringCount_;
    int wideCount_;
    const u32* code_;
    const char** strings_;
    const wchar_t** wideStrings_;

public:
    enum Magic {
        MAGIC = 0x706B1A20,
        MAGIC_OLD = 0x201A706B,
        MAGIC_OTHER_ENDIAN = 0x201A6B70,
        MAGIC_OLD_OTHER_ENDIAN = 0x6B701A20,
    };

    struct Header {
        u32 magic;
        int stackSize;
        int codeSize;
        int wideDataSize;
        int wideCount;
        int stringDataSize;
        int stringCount;
        u32 reserved;
    };

    CCode();
    virtual ~CCode();
    virtual void AddReference() {}
    virtual void RemoveReference() {}

    // The two last parameters are not used
    bool Load(const char* name, const Header* header, u32 size, int, int);
    int GetStackSize() const { return stackSize_; }

private:
    void Clear();
};

// A function of the game that the scripts can call. It returns what the engine does next.
struct NativeFunction {
    int (*function)(CEngine* engine);
    const char* name;
    int argumentCount;
};

// What the scripts share
class CEnvironment {
private:
    friend class CEngine;

    int globalCount_;
    CValue* globals_;
    u32 functionCount_;
    const NativeFunction* functions_;

public:
    CEnvironment(int globalCount, const NativeFunction* functions, u32 functionCount);
    virtual ~CEnvironment();
    virtual void AddReference() {}
    virtual void RemoveReference() {}

    // NULL for a wrong index
    const NativeFunction* GetFunction(int index) const;
    // Forgets the code of the scripts. The ones that run keep theirs.
    void CollectGarbage();

private:
    void ResetGlobals();
};

// A text that lives until no value uses it
template <typename T> struct CollectedString {
    std::basic_string<T> text;
    int mark; // Of the last collection that found it in use
};

// Runs one script
class CEngine {
public:
    // A call in progress
    struct Frame {
        int stackSize;
        int level;
        int savedBase;
    };

    // A `try` in progress
    struct Handler {
        int pc;
        int stackSize;
        int frameCount;
    };

    enum State {
        STATE_EMPTY = 0,
        STATE_STOPPED = 1,
        STATE_WAITING = 2,
        STATE_FINISHED = 3, // The functions of the script can still run
        STATE_FAILED = 4,
    };

    // What a function of the game returns
    enum NativeResult {
        NATIVE_CONTINUE = 0,
        NATIVE_YIELD = 1, // The script waits until the next frame
        NATIVE_WAIT = 2,
        NATIVE_STOP = 3,
    };

    CEngine();
    ~CEngine();

    void Push(const CValue& value) { stack_[stackSize_++] = value; }
    void Pop(CValue& value) { value = stack_[--stackSize_]; }
    void PushInt(int number) {
        CValue value;
        value.SetInt(number);
        Push(value);
    }
    void PushNull() { PushInt(0); }
    void PushZero() {
        CValue& value = stack_[stackSize_++];
        value.type_ = CValue::TYPE_INT;
        value.bits_ = 0;
    }
    int PopInt() {
        CValue value;
        Pop(value);
        return value.ToInt();
    }
    void PushFloat(float number) {
        CValue value;
        value.SetFloat(number);
        Push(value);
    }
    float PopFloat() {
        CValue value;
        Pop(value);
        return value.ToFloat();
    }
    void PushString(const char* text) {
        CValue value;
        value.SetStringPointer(text);
        Push(value);
    }
    void PushWString(const wchar_t* text) {
        CValue value;
        value.SetWStringPointer(text);
        Push(value);
    }
    const char* PopString() {
        CValue value;
        Pop(value);
        return ToString(value);
    }
    const wchar_t* PopWString() {
        CValue value;
        Pop(value);
        return ToWString(value);
    }
    CValue* PopReference() {
        CValue value;
        Pop(value);
        return value.ToReference();
    }
    void Init(CCode* code, CEnvironment* environment, int frameCapacity, int baseCount, int handlerCapacity);
    int Run(); // Until the script waits or ends. Returns the state.
    bool Call(CValue* result, int function, int argumentCount, const CValue* arguments);
    bool Reset(); // Stops the script
    State GetState() const { return static_cast<State>(state_); }
    CEnvironment* GetEnvironment() const { return environment_; }
    void SetID(int id);
    static void SetNextID(int id);
    CValue* PopArray(int* count);
    // Of the last argument
    bool IsIntArgument() const;
    void GetThis(CValue& value) const;
    bool IsStringArgument() const;
    void Drop(int count) { stackSize_ -= count; }

    // The number of arguments is in the code, after the call
    u32 Fetch() { return code_->code_[pc_++]; }
    int FetchArgumentCount() { return Fetch(); }
    void GetArgument(int index, CValue& value) const; // 0 is the last one
    int GetIntArgument(int index) const;

    const char* ToString(const CValue& value) const;
    const wchar_t* ToWString(const CValue& value) const;
    std::string ToStdString(const CValue& value) const;
    std::wstring ToStdWString(const CValue& value) const;
    int ParseInt(const CValue& text) const;
    int ParseWInt(const CValue& text) const;
    // Copies of the texts, which live until no value uses them
    const char* AllocString(const std::string& text);
    const wchar_t* AllocWString(const std::wstring& text);

    // Deletes the ones without a use when there are more than `limit`
    static void CollectGarbage(int limit, int);

    void SetThis(const CValue& value);
    void GetThrown(CValue& value) const;
    void Interrupt(const CValue& value); // Throws a value

private:
    void OnCallBegin();
    void OnCallEnd();
    void PushFrame(int level);
    void PopFrame();
    void PushReturn();
    CValue* GetVariable(int level, int index);
    void DoUnary(int operation);
    void DoArithmetic(int operation);
    void DoBitwise(int operation);
    void DoComparison(int operation);
    void TextToInt(CValue& value) {
        if (value.IsString()) {
            value.SetInt(ParseInt(value));
        }
        if (value.IsWString()) {
            value.SetInt(ParseWInt(value));
        }
    }
    int Execute(int isCall); // Returns the next state
    bool Unwind(); // Goes to the last handler. False if there is none.
    static void Mark(const CValue& value);

    static int sNextID;
    static int sMark;
    static int sAllocationCount; // Since the last collection
    static std::map<const char*, CollectedString<char>*>* sStrings;
    static std::map<const wchar_t*, CollectedString<wchar_t>*>* sWStrings;
    static std::set<CEngine*>* sEngines;

    int id_;
    CCode* code_;
    CEnvironment* environment_;
    int frameCapacity_;
    int levelCount_;
    int handlerCapacity_;
    void* buffer_; // For all of the lists below
    int state_;
    int pc_;
    int stackSize_;
    CValue* stack_;
    int frameCount_;
    Frame* frames_;
    int returnCount_;
    int* returns_;
    int* bases_; // Where the variables of each level start in the stack
    int handlerCount_;
    Handler* handlers_;
    CValue this_;
    CValue thrown_;
    bool isInterrupted_;
    CValue interruptValue_;
};

} // namespace NPpu

#endif
