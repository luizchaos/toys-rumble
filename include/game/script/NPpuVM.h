#ifndef GAME_SCRIPT_NPPUVM_H
#define GAME_SCRIPT_NPPUVM_H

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

    void SetInt(int value) {
        type_ = TYPE_INT;
        bits_ = value;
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

// Incomplete
class CEngine {
public:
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
    int PopInt() {
        CValue value;
        Pop(value);
        return value.ToInt();
    }

    void SetThis(const CValue& value);
    const char* ToString(const CValue& value) const;
    const wchar_t* ToWString(const CValue& value) const;

private:
    u8 unk0[0x24];
    int stackSize_;
    CValue* stack_;
    u8 unk2C[0x38];
};

} // namespace NPpu

#endif
