#ifndef GAME_SCRIPT_NPPUVM_H
#define GAME_SCRIPT_NPPUVM_H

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

// Incomplete. A compiled script.
struct Code {
    u8 unk0[0x14];
    const u32* code;
};

// Incomplete
class CEnvironment {
private:
    int globalCount_;
    CValue* globals_;
    u32 nativeCount_;
    const void* natives_;

public:
    virtual ~CEnvironment();

    // Deletes the objects that no variable uses
    void CollectGarbage();
};

// Incomplete
class CEngine {
public:
    enum State {
        STATE_EMPTY = 0,
        STATE_STOPPED = 1,
        STATE_WAITING = 2,
        STATE_FINISHED = 3, // The functions of the script can still run
        STATE_FAILED = 4,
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
    void Init(Code* code, CEnvironment* environment, int frameCapacity, int baseCount, int handlerCapacity);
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
    u32 Fetch() { return code_->code[pc_++]; }
    int FetchArgumentCount() { return Fetch(); }
    void GetArgument(int index, CValue& value) const; // 0 is the last one
    int GetIntArgument(int index) const;

    const char* ToString(const CValue& value) const;
    const wchar_t* ToWString(const CValue& value) const;
    // Copies of the texts, which live until no value uses them
    const char* AllocString(const std::string& text);
    const wchar_t* AllocWString(const std::wstring& text);

    void SetThis(const CValue& value);

private:
    int id_;
    Code* code_;
    CEnvironment* environment_;
    u8 unkC[0x10];
    int state_;
    int pc_;
    int stackSize_;
    CValue* stack_;
    u8 unk2C[0x38];
};

} // namespace NPpu

#endif
