#include "game/script/NPpuVM.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "revolution/enc.h"

namespace NPpu {

CCode::CCode() : code_(NULL), strings_(NULL), wideStrings_(NULL) {}

inline void CCode::Clear() {
    if (strings_ != NULL) {
        free(strings_);
    }
    strings_ = NULL;
    if (wideStrings_ != NULL) {
        free(wideStrings_);
    }
    wideStrings_ = NULL;
    code_ = NULL;
}

CCode::~CCode() {
    Clear();
}

bool CCode::Load(const char* name, const Header* header, u32, int, int) {
    Clear();
    name_ = name;

    switch (header->magic) {
        case MAGIC_OLD:
        case MAGIC:
            break;
        case MAGIC_OTHER_ENDIAN:
            name_ = NULL;
            return false;
        case MAGIC_OLD_OTHER_ENDIAN:
            name_ = NULL;
            return false;
        default:
            name_ = NULL;
            return false;
    }

    stackSize_ = header->stackSize;
    codeSize_ = header->codeSize;
    stringCount_ = header->stringCount;
    wideCount_ = header->wideCount;
    code_ = reinterpret_cast<const u32*>(header + 1);

    u32 size = wideCount_ * sizeof(const wchar_t*);
    if (size != 0) {
        wideStrings_ = static_cast<const wchar_t**>(malloc(size));
        if (header->wideDataSize != 0) {
            u32 address = codeSize_;
            address = static_cast<u32>(address + reinterpret_cast<u32>(header)); // The cast changes the code
            const wchar_t* text = reinterpret_cast<const wchar_t*>(address + sizeof(Header));
            for (int i = 0; i < wideCount_; i++) {
                wideStrings_[i] = text;
                while (*text++ != L'\0') {}
            }
        }
    }

    size = stringCount_ * sizeof(const char*);
    if (size != 0) {
        strings_ = static_cast<const char**>(malloc(size));
        if (header->stringDataSize != 0) {
            u32 address = codeSize_ + header->wideDataSize;
            address = static_cast<u32>(address + reinterpret_cast<u32>(header));
            const char* text = reinterpret_cast<const char*>(address + sizeof(Header));
            for (int i = 0; i < stringCount_; i++) {
                strings_[i] = text;
                while (*text++ != '\0') {}
            }
        }
    }
    return true;
}

int Slice::ToInt() const {
    if (IsInt()) {
        return bits_;
    }
    if (type_ == TYPE_FLOAT) {
        return AsFloat();
    }
    return 0;
}

bool Slice::IsFloat() const {
    return type_ == TYPE_FLOAT;
}

bool Slice::IsNull() const {
    return type_ == TYPE_REFERENCE && AsReference() == NULL;
}

bool Slice::ToBool() const {
    if (IsInt()) {
        return bits_ != 0;
    }
    if (type_ == TYPE_FLOAT) {
        float value = AsFloat();
        return value != 0.0f;
    }
    if (type_ == TYPE_REFERENCE) {
        return !IsNull();
    }
    return true;
}

float Slice::ToFloat() const {
    if (type_ == TYPE_FLOAT) {
        return AsFloat();
    }
    if (IsInt()) {
        return bits_;
    }
    return 0.0f;
}

Slice* Slice::ToReference() const {
    return AsReference();
}

int CEngine::ParseInt(const CValue& value) const {
    if (!value.IsString()) {
        return 0;
    }
    const char* text;
    if (value.type_ == CValue::TYPE_STRING_POINTER) {
        text = value.AsString();
    } else {
        int index = value.bits_;
        if (code_->strings_ != NULL && index >= 0 && index < code_->stringCount_) {
            text = code_->strings_[index];
        } else {
            text = NULL;
        }
    }
    return atoi(text);
}

int CEngine::ParseWInt(const CValue& value) const {
    if (!value.IsWString()) {
        return 0;
    }
    const wchar_t* text;
    if (value.type_ == CValue::TYPE_WSTRING_POINTER) {
        text = value.AsWString();
    } else {
        int index = value.bits_;
        if (code_->wideStrings_ != NULL && index >= 0 && index < code_->wideCount_) {
            text = code_->wideStrings_[index];
        } else {
            text = NULL;
        }
    }
    return wcstol(text, NULL, 10);
}

void Slice::Increment() {
    const Slice& old = *this;
    if (old.IsInt()) {
        int value = old.ToInt();
        type_ = TYPE_INT;
        bits_ = value + 1;
    } else {
        switch (old.type_) {
            case TYPE_FLOAT:
                SetFloat(AsFloat() + 1.0f);
                break;
            case TYPE_REFERENCE:
                if (!old.IsNull()) {
                    SetReference(AsReference() + 1);
                }
                break;
        }
    }
}

void Slice::SetReference(Slice* target) {
    type_ = TYPE_REFERENCE;
    bits_ = reinterpret_cast<int>(target);
}

void Slice::Decrement() {
    const Slice& old = *this;
    if (old.IsInt()) {
        int value = old.ToInt();
        type_ = TYPE_INT;
        bits_ = value - 1;
    } else {
        switch (old.type_) {
            case TYPE_FLOAT:
                SetFloat(AsFloat() - 1.0f);
                break;
            case TYPE_REFERENCE:
                if (!old.IsNull()) {
                    SetReference(AsReference() - 1);
                }
                break;
        }
    }
}

inline void CEnvironment::ResetGlobals() {
    if (globals_ != NULL) {
        free(globals_);
    }
    if (globalCount_ != 0) {
        u32 size = globalCount_ * sizeof(CValue);
        globals_ = static_cast<CValue*>(malloc(size));
        memset(globals_, 0, size);
    }
}

CEnvironment::CEnvironment(int globalCount, const NativeFunction* functions, u32 functionCount)
    : globals_(NULL), functionCount_(0), functions_(NULL) {
    globalCount_ = globalCount;
    ResetGlobals();
    functionCount_ = functionCount;
    functions_ = functions;
}

CEnvironment::~CEnvironment() {
    if (globals_ != NULL) {
        free(globals_);
    }
}

const NativeFunction* CEnvironment::GetFunction(int index) const {
    if (index >= 0 && index <= functionCount_) { // One too many
        return &functions_[index];
    }
    return NULL;
}

int CEngine::sMark;
int CEngine::sAllocationCount;
std::map<const char*, CollectedString<char>*>* CEngine::sStrings;
std::map<const wchar_t*, CollectedString<wchar_t>*>* CEngine::sWStrings;
std::set<CEngine*>* CEngine::sEngines;

CEngine::CEngine() : id_(sNextID++), code_(NULL), environment_(NULL), state_(STATE_EMPTY) {
    buffer_ = NULL;
    stack_ = NULL;
    frames_ = NULL;
    returns_ = NULL;
    bases_ = NULL;
    handlers_ = NULL;
    this_.SetInt(0);
    thrown_.SetInt(0);
}

CEngine::~CEngine() {
    sEngines->erase(sEngines->find(this));
    if (buffer_ != NULL) {
        free(buffer_);
    }
    if (environment_ != NULL) {
        environment_->RemoveReference();
    }
    if (code_ != NULL) {
        code_->RemoveReference();
    }
}

void CEngine::Init(CCode* code, CEnvironment* environment, int frameCapacity, int levelCount, int handlerCapacity) {
    if (sStrings == NULL) {
        sStrings = new std::map<const char*, CollectedString<char>*>;
    }
    if (sWStrings == NULL) {
        sWStrings = new std::map<const wchar_t*, CollectedString<wchar_t>*>;
    }
    if (sEngines == NULL) {
        sEngines = new std::set<CEngine*>;
    }
    sEngines->insert(this);

    code->AddReference();
    code_ = code;
    environment->AddReference();
    environment_ = environment;
    frameCapacity_ = frameCapacity;
    levelCount_ = levelCount;
    handlerCapacity_ = handlerCapacity;

    buffer_ = malloc(code_->GetStackSize() * sizeof(CValue) + frameCapacity * sizeof(int) + frameCapacity * sizeof(Frame) +
                     handlerCapacity * sizeof(Handler) + levelCount * sizeof(int));
    handlers_ = static_cast<Handler*>(buffer_);
    bases_ = reinterpret_cast<int*>(handlers_ + handlerCapacity_);
    returns_ = bases_ + levelCount_;
    frames_ = reinterpret_cast<Frame*>(returns_ + frameCapacity_);
    stack_ = reinterpret_cast<CValue*>(frames_ + frameCapacity_);

    state_ = STATE_STOPPED;
    pc_ = 0;
    stackSize_ = 0;
    memset(stack_, 0, code_->GetStackSize() * sizeof(CValue));
    frameCount_ = 0;
    returnCount_ = 0;
    memset(returns_, 0, frameCapacity_ * sizeof(int));
    memset(bases_, 0, levelCount_ * sizeof(int));
    handlerCount_ = 0;
    isInterrupted_ = false;
}

// The high byte of an instruction. The rest is its operand.
enum Operation {
    OP_NOP,
    OP_LINE, // Two words about the source follow it
    OP_NONE,
    OP_NEGATE,
    OP_COMPLEMENT,
    OP_ADD,
    OP_SUBTRACT,
    OP_MULTIPLY,
    OP_DIVIDE,
    OP_REMAINDER,
    OP_STORE,
    OP_EQUAL,
    OP_NOT_EQUAL,
    OP_GREATER,
    OP_LESS,
    OP_GREATER_EQUAL,
    OP_LESS_EQUAL,
    OP_NOT,
    OP_BOTH,
    OP_EITHER,
    OP_AND,
    OP_XOR,
    OP_OR,
    OP_SHIFT_RIGHT,
    OP_SHIFT_LEFT,
    OP_LOAD,
    OP_CALL,
    OP_CALL_NATIVE,
    OP_JUMP,
    OP_JUMP_IF_FALSE,
    OP_RETURN,
    OP_DROP,
    OP_ENTER,
    OP_LOAD_ELEMENT,
    OP_STORE_ELEMENT,
    OP_END,
    OP_JUMP_IF_TRUE,
    OP_JUMP_IF_FALSE_KEEP, // These two keep the value when they jump
    OP_JUMP_IF_TRUE_KEEP,
    OP_PUSH_THIS,
    OP_CALL_NATIVE_OTHER,
    OP_IS_BETWEEN,
    OP_SELECT,
    OP_DUPLICATE,
    OP_CALL_VALUE,
    OP_INCREMENT_BEFORE, // These four change what the next load does
    OP_INCREMENT_AFTER,
    OP_DECREMENT_BEFORE,
    OP_DECREMENT_AFTER,
    OP_LOAD_REFERENCE,
    OP_ADDRESS,
    OP_ADDRESS_ELEMENT,
    OP_STORE_REFERENCE,
    OP_PUSH_NULL,
    OP_CHECK_ARGUMENT,
    OP_INDEX_2, // Joins the indices of an array of two dimensions
    OP_INDEX_3,
    OP_INDEX_4,
    OP_LOAD_REFERENCE_ELEMENT,
    OP_ADDRESS_REFERENCE_ELEMENT,
    OP_STORE_REFERENCE_ELEMENT,
    OP_GET_TYPE,
    OP_SWAP,
    OP_PUSH_INT,
    OP_PUSH_SHORT,
    OP_PUSH_FLOAT,
    OP_PUSH_STRING,
    OP_PUSH_WSTRING,
    OP_PUSH_FUNCTION,
    OP_TRY,
    OP_TRY_END,
    OP_PUSH_THROWN,
    OP_POP_THROWN,
    OP_THROW,
    OP_NOP_OTHER,
    OP_SWITCH,
    OP_SWITCH_TABLE,
    OP_CASE,
};

void CEngine::SetThis(const CValue& value) {
    this_ = value;
}

void CEngine::GetThis(CValue& value) const {
    value = this_;
}

CValue* CEngine::PopArray(int* count) {
    *count = CValue(stack_[--stackSize_]).ToInt();
    return stack_[--stackSize_].ToReference();
}

bool CEngine::IsIntArgument() const {
    return stack_[stackSize_ - 1].IsInt();
}

bool CEngine::IsStringArgument() const {
    return stack_[stackSize_ - 1].IsString();
}

void CEngine::GetArgument(int index, CValue& value) const {
    value = stack_[stackSize_ - index - 1];
}

int CEngine::GetIntArgument(int index) const {
    return CValue(stack_[stackSize_ - index - 1]).ToInt();
}

void CEngine::PushFrame(int level) {
    frames_[frameCount_].stackSize = stackSize_;
    frames_[frameCount_].level = level;
    frames_[frameCount_++].savedBase = bases_[level];
}

void CEngine::OnCallEnd() {}

void CEngine::OnCallBegin() {}

void CEngine::PopFrame() {
    while (handlerCount_ > 0) {
        Handler& handler = handlers_[handlerCount_ - 1];
        if (handler.frameCount != frameCount_) {
            break;
        }
        handlerCount_--;
    }
    Frame& frame = frames_[--frameCount_];
    stackSize_ = frame.stackSize;
    bases_[frame.level] = frame.savedBase;
    if (returnCount_ > 0) {
        pc_ = returns_[--returnCount_];
    }
}

int CEngine::Run() {
    switch (state_) {
        case STATE_STOPPED:
        case STATE_WAITING:
            state_ = Execute(false);
            break;
        case STATE_FINISHED:
        case STATE_FAILED:
            break;
        default:
            state_ = STATE_FAILED;
            break;
    }
    return state_;
}

bool CEngine::Reset() {
    if (state_ < STATE_STOPPED || state_ > STATE_FINISHED) {
        return false;
    }
    pc_ = 0;
    stackSize_ = 0;
    frameCount_ = 0;
    returnCount_ = 0;
    state_ = STATE_FINISHED;
    return true;
}

bool CEngine::Call(CValue* result, int function, int argumentCount, const CValue* arguments) {
    switch (state_) {
        case STATE_STOPPED:
        case STATE_WAITING:
            break;
        default:
            return false;
    }
    for (int i = 0; i < argumentCount; i++) {
        Push(arguments[i]);
    }
    PushReturn();
    pc_ = function;
    state_ = Execute(true);
    switch (state_) {
        default:
            state_ = STATE_FAILED;
            break;
        case STATE_WAITING:
            Pop(*result);
            break;
        case STATE_FINISHED:
            break;
    }
    return true;
}

// Twice: PopFrame takes one, and the other stays below it
void CEngine::PushReturn() {
    returns_[returnCount_] = pc_;
    returns_[returnCount_++] = pc_;
}

void CEngine::Interrupt(const CValue& value) {
    isInterrupted_ = true;
    interruptValue_ = value;
}

CValue* CEngine::GetVariable(int level, int index) {
    if (level >= 0) {
        return &stack_[bases_[level] + index];
    }
    if (level == -1) {
        return &environment_->globals_[index];
    }
}

void CEngine::DoUnary(int operation) {
    CValue& value = stack_[stackSize_ - 1];
    int number;
    switch (value.type_) {
        case CValue::TYPE_REFERENCE:
            if (operation == OP_NOT) {
                value.SetInt(value.IsNull());
            } else {
                value.SetReference(NULL);
            }
            return;
        case CValue::TYPE_FUNCTION:
            value.SetFunction(0);
            return;
        case CValue::TYPE_FLOAT: {
            float real = value.ToFloat();
            switch (operation) {
                case OP_NEGATE:
                    value.SetFloat(-real);
                    break;
                case OP_NOT:
                    value.SetFloat(!real);
                    break;
                case OP_COMPLEMENT:
                    value.SetInt(0);
                    break;
            }
            return;
        }
        case CValue::TYPE_STRING:
        case CValue::TYPE_STRING_POINTER:
            number = ParseInt(value);
            break;
        case CValue::TYPE_WSTRING:
        case CValue::TYPE_WSTRING_POINTER:
            number = ParseWInt(value);
            break;
        case CValue::TYPE_INT:
            number = value.ToInt();
            break;
        default:
            return;
    }
    switch (operation) {
        case OP_NEGATE:
            value.SetInt(-number);
            break;
        case OP_NOT:
            value.SetInt(!number);
            break;
        case OP_COMPLEMENT:
            value.SetInt(~number);
            break;
    }
}

void CEngine::DoArithmetic(int operation) {
    CValue right;
    CValue left;
    Pop(right);
    TextToInt(right);
    Pop(left);
    TextToInt(left);

    CValue result;
    bool isRightReference = right.IsReference();
    bool isLeftReference = left.IsReference();
    if (isRightReference || isLeftReference) {
        result.SetReference(NULL);
        switch (operation) {
            case OP_ADD:
                if (isRightReference && isLeftReference) {
                    break;
                }
                if (isRightReference && !right.IsNull()) {
                    CValue* target = right.ToReference();
                    target += left.ToInt();
                    result.SetReference(target);
                    break;
                }
                if (isLeftReference && !left.IsNull()) {
                    CValue* target = left.ToReference();
                    target += right.ToInt();
                    result.SetReference(target);
                }
                break;
            case OP_SUBTRACT:
                if (isLeftReference && !left.IsNull() && !right.IsNull()) {
                    if (isRightReference) {
                        CValue* b = right.ToReference();
                        CValue* a = left.ToReference();
                        result.SetInt(a - b);
                    } else if (right.IsInt()) {
                        CValue* target = left.ToReference();
                        target -= right.ToInt();
                        result.SetReference(target);
                    }
                }
                break;
        }
        Push(result);
        return;
    }

    if (right.IsFloat() || left.IsFloat()) {
        float b = right.ToFloat();
        float a = left.ToFloat();
        float value;
        switch (operation) {
            case OP_ADD:
                value = a + b;
                break;
            case OP_SUBTRACT:
                value = a - b;
                break;
            case OP_MULTIPLY:
                if (0.0f == a || 0.0f == b) {
                    value = 0.0f;
                } else if (1.0f == a) {
                    value = b;
                } else if (1.0f == b) {
                    value = a;
                } else if (-1.0f == a) {
                    value = -b;
                } else if (-1.0f == b) {
                    value = -a;
                } else {
                    value = a * b;
                }
                break;
            case OP_DIVIDE:
                if (0.0f == a) {
                    value = 0.0f;
                } else if (1.0f == b) {
                    value = a;
                } else if (-1.0f == b) {
                    value = -a;
                } else if (a == b) {
                    value = 1.0f;
                } else if (a == -b) {
                    value = -1.0f;
                } else {
                    value = a / b;
                }
                break;
            case OP_REMAINDER:
                value = 0.0f;
                break;
        }
        result.SetFloat(value);
    } else {
        int b = right.ToInt();
        int a = left.ToInt();
        int value;
        switch (operation) {
            case OP_ADD:
                value = a + b;
                break;
            case OP_SUBTRACT:
                value = a - b;
                break;
            case OP_MULTIPLY:
                value = a * b;
                break;
            case OP_DIVIDE:
                value = a / b;
                break;
            case OP_REMAINDER:
                value = a % b;
                break;
        }
        result.SetInt(value);
    }
    Push(result);
}

void CEngine::DoBitwise(int operation) {
    CValue right;
    CValue left;
    Pop(right);
    TextToInt(right);
    Pop(left);
    TextToInt(left);

    if (right.IsReference() || left.IsReference()) {
        stack_[stackSize_++].SetReference(NULL);
        return;
    }

    CValue result;
    if (right.IsFloat() || left.IsFloat()) {
        result.SetInt(0);
    } else {
        int b = right.ToInt();
        int a = left.ToInt();
        int value;
        switch (operation) {
            case OP_AND:
                value = a & b;
                break;
            case OP_XOR:
                value = a ^ b;
                break;
            case OP_OR:
                value = a | b;
                break;
            case OP_SHIFT_RIGHT:
                value = a >> b;
                break;
            case OP_SHIFT_LEFT:
                value = a << b;
                break;
        }
        result.SetInt(value);
    }
    Push(result);
}

void CEngine::DoComparison(int operation) {
    CValue right;
    CValue left;
    Pop(right);
    TextToInt(right);
    Pop(left);
    TextToInt(left);

    int result = 0;
    bool isRightReference = right.IsReference();
    bool isLeftReference = left.IsReference();
    if (isRightReference && isLeftReference) {
        bool isRightNull = right.ToReference() == NULL;
        bool isLeftNull = left.ToReference() == NULL;
        if (isRightNull || isLeftNull) {
            switch (operation) {
                case OP_EQUAL:
                    result = isRightNull && isLeftNull;
                    break;
                case OP_NOT_EQUAL:
                    result = !isRightNull || !isLeftNull;
                    break;
            }
        } else {
            CValue* b = right.ToReference();
            CValue* a = left.ToReference();
            switch (operation) {
                case OP_EQUAL:
                    result = b == a;
                    break;
                case OP_NOT_EQUAL:
                    result = b != a;
                    break;
                case OP_GREATER:
                    result = a > b;
                    break;
                case OP_LESS:
                    result = a < b;
                    break;
                case OP_GREATER_EQUAL:
                    result = a >= b;
                    break;
                case OP_LESS_EQUAL:
                    result = a <= b;
                    break;
            }
        }
        PushInt(result);
        return;
    }
    if (isRightReference || isLeftReference) {
        PushInt(0);
        return;
    }

    if (right.IsFloat() || left.IsFloat()) {
        float b = right.ToFloat();
        float a = left.ToFloat();
        switch (operation) {
            case OP_EQUAL:
                result = b == a;
                break;
            case OP_NOT_EQUAL:
                result = !(b == a);
                break;
            case OP_GREATER:
                result = a > b;
                break;
            case OP_LESS:
                result = a < b;
                break;
            case OP_GREATER_EQUAL:
                result = a >= b;
                break;
            case OP_LESS_EQUAL:
                result = a <= b;
                break;
            case OP_BOTH:
                result = static_cast<int>(b) && static_cast<int>(a);
                break;
            case OP_EITHER:
                result = static_cast<int>(b) || static_cast<int>(a);
                break;
        }
    } else {
        int b = right.ToInt();
        int a = left.ToInt();
        switch (operation) {
            case OP_EQUAL:
                result = a == b;
                break;
            case OP_NOT_EQUAL:
                result = a != b;
                break;
            case OP_GREATER:
                result = a > b;
                break;
            case OP_LESS:
                result = a < b;
                break;
            case OP_GREATER_EQUAL:
                result = a >= b;
                break;
            case OP_LESS_EQUAL:
                result = a <= b;
                break;
            case OP_BOTH:
                result = b && a;
                break;
            case OP_EITHER:
                result = b || a;
                break;
        }
    }
    PushInt(result);
}

#pragma opt_dead_assignments off // For OP_CHECK_ARGUMENT
int CEngine::Execute(int isCall) {
    u32 code;
    int operation;
    int returnCount;
    int change;
    if (isCall) {
        returnCount = returnCount_;
    }
    if (!isCall && isInterrupted_) {
        isInterrupted_ = false;
        thrown_ = interruptValue_;
        if (!Unwind()) {
            pc_ = 0;
            stackSize_ = 0;
            frameCount_ = 0;
            returnCount_ = 0;
            return STATE_FINISHED;
        }
    }

    change = OP_NONE;
    while (true) {
        code = code_->code_[pc_++];
        operation = static_cast<int>(code) >> 24;
        if (operation == OP_LINE) {
            OnCallBegin();
            pc_ += 2;
            code = code_->code_[pc_++];
            operation = static_cast<int>(code) >> 24;
            OnCallEnd();
        }

        switch (operation) {
            case OP_NOP:
            case OP_NONE:
            case OP_NOP_OTHER:
                break;
            case OP_DUPLICATE: {
                CValue value;
                GetArgument(0, value);
                Push(value);
                break;
            }
            case OP_DROP: {
                CValue value;
                Pop(value);
                break;
            }
            case OP_NEGATE:
            case OP_COMPLEMENT:
            case OP_NOT:
                DoUnary(operation);
                break;
            case OP_ADD:
            case OP_SUBTRACT:
            case OP_MULTIPLY:
            case OP_DIVIDE:
            case OP_REMAINDER:
                DoArithmetic(operation);
                break;
            case OP_EQUAL:
            case OP_NOT_EQUAL:
            case OP_GREATER:
            case OP_LESS:
            case OP_GREATER_EQUAL:
            case OP_LESS_EQUAL:
            case OP_BOTH:
            case OP_EITHER:
                DoComparison(operation);
                break;
            case OP_AND:
            case OP_XOR:
            case OP_OR:
            case OP_SHIFT_RIGHT:
            case OP_SHIFT_LEFT:
                DoBitwise(operation);
                break;
            case OP_PUSH_INT:
                PushInt(Fetch());
                break;
            case OP_PUSH_SHORT:
                PushInt(static_cast<int>(code << 8) >> 8);
                break;
            case OP_PUSH_FLOAT:
                PushFloat(*reinterpret_cast<const float*>(&code_->code_[pc_++]));
                break;
            case OP_PUSH_STRING: {
                CValue value;
                value.SetString(code & 0xFFFFFF);
                Push(value);
                break;
            }
            case OP_PUSH_WSTRING: {
                CValue value;
                value.SetWString(code & 0xFFFFFF);
                Push(value);
                break;
            }
            case OP_PUSH_FUNCTION: {
                CValue value;
                value.SetFunction(code & 0xFFFFFF);
                Push(value);
                break;
            }
            case OP_INCREMENT_BEFORE:
            case OP_INCREMENT_AFTER:
            case OP_DECREMENT_BEFORE:
            case OP_DECREMENT_AFTER:
                change = operation;
                break;
            case OP_LOAD: {
                CValue* value = GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF);
                if (change == OP_INCREMENT_BEFORE) {
                    value->Increment();
                }
                if (change == OP_DECREMENT_BEFORE) {
                    value->Decrement();
                }
                Push(*value);
                if (change == OP_INCREMENT_AFTER) {
                    value->Increment();
                }
                if (change == OP_DECREMENT_AFTER) {
                    value->Decrement();
                }
                change = OP_NONE;
                break;
            }
            case OP_STORE:
                Pop(*GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF));
                break;
            case OP_LOAD_ELEMENT: {
                CValue* value = GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF);
                value += PopInt();
                if (change == OP_INCREMENT_BEFORE) {
                    value->Increment();
                }
                if (change == OP_DECREMENT_BEFORE) {
                    value->Decrement();
                }
                Push(*value);
                if (change == OP_INCREMENT_AFTER) {
                    value->Increment();
                }
                if (change == OP_DECREMENT_AFTER) {
                    value->Decrement();
                }
                change = OP_NONE;
                break;
            }
            case OP_LOAD_REFERENCE_ELEMENT: {
                CValue reference = *GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF);
                CValue* value = reference.ToReference();
                value += PopInt();
                if (change == OP_INCREMENT_BEFORE) {
                    value->Increment();
                }
                if (change == OP_DECREMENT_BEFORE) {
                    value->Decrement();
                }
                Push(*value);
                if (change == OP_INCREMENT_AFTER) {
                    value->Increment();
                }
                if (change == OP_DECREMENT_AFTER) {
                    value->Decrement();
                }
                change = OP_NONE;
                break;
            }
            case OP_ADDRESS:
            case OP_ADDRESS_ELEMENT: {
                CValue* target = GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF);
                if (operation == OP_ADDRESS_ELEMENT) {
                    target += PopInt();
                }
                CValue value;
                value.SetReference(target);
                Push(value);
                break;
            }
            case OP_ADDRESS_REFERENCE_ELEMENT: {
                CValue value = *GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF);
                CValue* target = value.ToReference();
                value.SetReference(target + PopInt());
                Push(value);
                break;
            }
            case OP_STORE_ELEMENT: {
                CValue* target = GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF);
                CValue value;
                Pop(value);
                target[PopInt()] = value;
                break;
            }
            case OP_STORE_REFERENCE_ELEMENT: {
                CValue reference = *GetVariable(static_cast<s8>((code >> 16) & 0xFF), code & 0xFFFF);
                CValue* target = reference.ToReference();
                CValue value;
                Pop(value);
                target[PopInt()] = value;
                break;
            }
            case OP_JUMP:
                pc_ = code & 0xFFFFFF;
                break;
            case OP_JUMP_IF_FALSE:
            case OP_JUMP_IF_TRUE:
            case OP_JUMP_IF_FALSE_KEEP:
            case OP_JUMP_IF_TRUE_KEEP: {
                CValue value;
                Pop(value);
                bool isJump = value.ToBool();
                if (operation == OP_JUMP_IF_FALSE || operation == OP_JUMP_IF_FALSE_KEEP) {
                    isJump = !isJump;
                }
                if (isJump) {
                    if (operation == OP_JUMP_IF_FALSE_KEEP || operation == OP_JUMP_IF_TRUE_KEEP) {
                        Push(value);
                    }
                    pc_ = code & 0xFFFFFF;
                }
                break;
            }
            case OP_CALL_NATIVE:
            case OP_CALL_NATIVE_OTHER: {
                OnCallBegin();
                const NativeFunction* function = environment_->GetFunction(code & 0xFFFFFF);
                int result = function->function(this);
                if (state_ != STATE_STOPPED && state_ != STATE_WAITING) {
                    result = NATIVE_STOP;
                }
                if (result == NATIVE_YIELD || result == NATIVE_WAIT) {
                    return STATE_WAITING;
                }
                if (result == NATIVE_CONTINUE) {
                    break;
                }
            }
            case OP_END:
                pc_ = 0;
                stackSize_ = 0;
                frameCount_ = 0;
                returnCount_ = 0;
                return state_ == STATE_FAILED ? STATE_FAILED : STATE_FINISHED;
            case OP_CALL_VALUE: { // The function is below its arguments
                int argumentCount = ((code >> 16) & 0xFF) - 1;
                PushReturn();
                stackSize_ -= argumentCount;
                pc_ = PopInt();
                for (int i = 0; i < argumentCount; i++) {
                    Push(stack_[stackSize_ + 1]);
                }
                break;
            }
            case OP_CALL:
                PushReturn();
                pc_ = code & 0xFFFFFF;
                break;
            case OP_RETURN: {
                CValue value;
                Pop(value);
                PopFrame();
                Push(value);
                if (isCall && returnCount_ < returnCount) {
                    return STATE_WAITING;
                }
                break;
            }
            case OP_ENTER: {
                u32 sizes = Fetch();
                int level = static_cast<int>(sizes) >> 24;
                int argumentCount = (sizes >> 16) & 0xFF;
                int variableCount = sizes & 0xFFFF;
                stackSize_ -= argumentCount;
                PushFrame(level);
                memset(&stack_[stackSize_ + argumentCount], 0, (variableCount - argumentCount) * sizeof(CValue));
                bases_[level] = stackSize_;
                stackSize_ += variableCount;
                break;
            }
            case OP_PUSH_THIS:
                Push(this_);
                break;
            case OP_CASE: {
                int value = Fetch();
                int target = code & 0xFFFFFF;
                int argument = GetIntArgument(0);
                if (argument == value) {
                    pc_ = target;
                    Drop(1);
                }
                break;
            }
            case OP_IS_BETWEEN: {
                CValue first;
                CValue last;
                CValue value;
                Pop(last);
                Pop(first);
                Pop(value);
                if (value.IsString()) {
                    value.SetInt(ParseInt(value));
                }
                if (first.IsString()) {
                    first.SetInt(ParseInt(first));
                }
                if (last.IsString()) {
                    last.SetInt(ParseInt(last));
                }
                if (value.IsWString()) {
                    value.SetInt(ParseWInt(value));
                }
                if (first.IsWString()) {
                    first.SetInt(ParseWInt(first));
                }
                if (last.IsWString()) {
                    last.SetInt(ParseWInt(last));
                }
                if (value.IsFloat() || first.IsFloat() || last.IsFloat()) {
                    float b = last.ToFloat();
                    float a = first.ToFloat();
                    float x = value.ToFloat();
                    PushInt((a <= x && x <= b) || (b <= x && x <= a));
                } else {
                    int b = last.ToInt();
                    int a = first.ToInt();
                    int x = value.ToInt();
                    PushInt((a <= x && x <= b) || (b <= x && x <= a));
                }
                break;
            }
            case OP_SELECT: {
                CValue yes;
                CValue no;
                Pop(no);
                Pop(yes);
                if (PopInt()) {
                    Push(yes);
                } else {
                    Push(no);
                }
                break;
            }
            case OP_LOAD_REFERENCE: {
                CValue reference;
                Pop(reference);
                if (reference.IsNull()) {
                    Push(reference);
                } else {
                    CValue* target = reference.ToReference();
                    if (stack_ <= target && target < stack_ + stackSize_) {
                        Push(*target);
                    } else if (environment_->globals_ <= target &&
                               target < environment_->globals_ + environment_->globalCount_) {
                        Push(*target);
                    } else {
                        PushInt(0);
                    }
                }
                break;
            }
            case OP_STORE_REFERENCE: {
                CValue reference;
                CValue value;
                Pop(value);
                Pop(reference);
                if (!reference.IsNull()) {
                    CValue* target = reference.ToReference();
                    if (stack_ <= target && target < stack_ + stackSize_) {
                        *target = value;
                    } else if (environment_->globals_ <= target &&
                               target < environment_->globals_ + environment_->globalCount_) {
                        *target = value;
                    }
                }
                break;
            }
            case OP_PUSH_NULL: {
                CValue value;
                value.SetReference(NULL);
                Push(value);
                break;
            }
            case OP_CHECK_ARGUMENT:
                if (GetIntArgument(0) >= 0) {
                    code = 0; // Not used
                }
                break;
            case OP_INDEX_2: {
                int size = Fetch();
                int x = PopInt();
                int y = PopInt();
                PushInt(x + y * size);
                break;
            }
            case OP_INDEX_3: {
                u32 sizes = Fetch();
                int x = PopInt();
                int y = PopInt();
                int z = PopInt();
                PushInt(x + (sizes >> 16) * (y + z * (sizes & 0xFFFF)));
                break;
            }
            case OP_INDEX_4: {
                u32 sizes = Fetch();
                int size = Fetch();
                int x = PopInt();
                int y = PopInt();
                int z = PopInt();
                int w = PopInt();
                PushInt(x + size * (y + (sizes >> 16) * (z + w * (sizes & 0xFFFF))));
                break;
            }
            case OP_GET_TYPE: {
                CValue value;
                Pop(value);
                PushInt(value.type_);
                break;
            }
            case OP_SWAP: {
                CValue first;
                Pop(first);
                CValue second;
                Pop(second);
                Push(first);
                Push(second);
                break;
            }
            case OP_TRY: {
                Handler& handler = handlers_[handlerCount_++];
                handler.pc = pc_;
                handler.stackSize = stackSize_;
                handler.frameCount = frameCount_;
                PushInt(1); // Unwind comes back to the same place with 0
                break;
            }
            case OP_TRY_END:
                handlerCount_--;
                break;
            case OP_PUSH_THROWN:
                Push(thrown_);
                break;
            case OP_POP_THROWN:
                Pop(thrown_);
                break;
            case OP_THROW:
                if (!Unwind()) {
                    returnCount_ = 0;
                    frameCount_ = 0;
                    stackSize_ = 0;
                    pc_ = 0;
                    return state_ == STATE_FAILED ? STATE_FAILED : STATE_FINISHED;
                }
                break;
            case OP_SWITCH: { // Each word after it has a value and an offset
                int start = pc_ - 1;
                int count = (code >> 16) & 0xFF;
                int otherOffset = static_cast<s16>(code & 0xFFFF);
                int value = PopInt();
                for (int i = 0; i < count; i++) {
                    u32 entry = Fetch();
                    if (value == static_cast<int>(entry) >> 16) {
                        pc_ = start + static_cast<s16>(entry);
                        goto next;
                    }
                }
                pc_ = start + otherOffset;
                break;
            }
            case OP_SWITCH_TABLE: { // Each word after it has two offsets
                int count = (code >> 16) & 0xFF;
                int start = pc_ - 1;
                int otherOffset = static_cast<s16>(code & 0xFFFF);
                int value = PopInt();
                if (value >= 0 && value < count) {
                    u32 entry = code_->code_[pc_ + value / 2];
                    int offset;
                    if (value & 1) {
                        offset = static_cast<int>(entry) >> 16;
                    } else {
                        offset = static_cast<s16>(entry);
                    }
                    pc_ = start + offset;
                } else {
                    pc_ = start + otherOffset;
                }
                break;
            }
            default:
                return STATE_FAILED;
        }
    next:;
    }
}
#pragma opt_dead_assignments reset

bool CEngine::Unwind() {
    while (handlerCount_ > 0) {
        Handler& handler = handlers_[handlerCount_ - 1];
        if (handler.frameCount == frameCount_) {
            handlerCount_--;
            pc_ = handler.pc;
            stackSize_ = handler.stackSize;
            PushInt(0);
            return true;
        }
        PopFrame();
    }
    return false;
}

void CEngine::SetID(int id) {
    id_ = id;
}

void CEngine::SetNextID(int id) {
    sNextID = id;
}

const char* CEngine::ToString(const CValue& value) const {
    static char sBuffer[32];

    if (value.type_ == CValue::TYPE_STRING) {
        return code_->strings_[value.bits_];
    }
    if (value.type_ == CValue::TYPE_STRING_POINTER) {
        return value.AsString();
    }
    if (value.IsInt()) {
        snprintf(sBuffer, sizeof(sBuffer), "%d", value.ToInt());
    } else if (value.type_ == CValue::TYPE_FLOAT) {
        snprintf(sBuffer, sizeof(sBuffer), "%g", value.ToFloat());
    } else {
        sBuffer[0] = '\0';
    }
    return sBuffer;
}

const wchar_t* CEngine::ToWString(const CValue& value) const {
    static wchar_t sBuffer[32];

    if (value.type_ == CValue::TYPE_WSTRING) {
        return code_->wideStrings_[value.bits_];
    }
    if (value.type_ == CValue::TYPE_WSTRING_POINTER) {
        return value.AsWString();
    }
    if (value.IsInt()) {
        swprintf(sBuffer, 32, L"%d", value.ToInt());
    } else if (value.type_ == CValue::TYPE_FLOAT) {
        swprintf(sBuffer, 32, L"%g", value.ToFloat());
    } else {
        sBuffer[0] = L'\0';
    }
    return sBuffer;
}

static inline std::wstring ToUnicode(const std::string& text);
static inline std::string ToShiftJIS(const std::wstring& text);

int CEngine::sNextID = 1;

std::string CEngine::ToStdString(const CValue& value) const {
    if (value.IsString()) {
        return std::string(ToString(value));
    }
    if (value.IsWString()) {
        return ToShiftJIS(std::wstring(ToWString(value)));
    }
    return std::string("");
}

std::wstring CEngine::ToStdWString(const CValue& value) const {
    if (value.IsWString()) {
        return std::wstring(ToWString(value));
    }
    if (value.IsString()) {
        return ToUnicode(std::string(ToString(value)));
    }
    return std::wstring(L"");
}

void CEngine::GetThrown(CValue& value) const {
    value = thrown_;
}

const char* CEngine::AllocString(const std::string& text) {
    sAllocationCount++;
    CollectedString<char>* string = new CollectedString<char>;
    string->text = text;
    string->mark = sMark;
    sStrings->insert(std::map<const char*, CollectedString<char>*>::value_type(string->text.c_str(), string));
    return string->text.c_str();
}

const wchar_t* CEngine::AllocWString(const std::wstring& text) {
    sAllocationCount++;
    CollectedString<wchar_t>* string = new CollectedString<wchar_t>;
    string->text = text;
    string->mark = sMark;
    sWStrings->insert(std::map<const wchar_t*, CollectedString<wchar_t>*>::value_type(string->text.c_str(), string));
    return string->text.c_str();
}

inline void CEngine::Mark(const CValue& value) {
    if (value.type_ == CValue::TYPE_STRING_POINTER) {
        std::map<const char*, CollectedString<char>*>& strings = *sStrings;
        std::map<const char*, CollectedString<char>*>::iterator it = strings.find(value.AsString());
        if (it != strings.end()) {
            it->second->mark = sMark;
        }
    } else if (value.type_ == CValue::TYPE_WSTRING_POINTER) {
        std::map<const wchar_t*, CollectedString<wchar_t>*>& strings = *sWStrings;
        std::map<const wchar_t*, CollectedString<wchar_t>*>::iterator it = strings.find(value.AsWString());
        if (it != strings.end()) {
            it->second->mark = sMark;
        }
    }
}

void CEngine::CollectGarbage(int limit, int) {
    if (sAllocationCount > limit) {
        sAllocationCount = 0;
        sMark++;

        CEnvironment* environment = NULL;
        for (std::set<CEngine*>::iterator it = sEngines->begin(); it != sEngines->end(); ++it) {
            CEngine* engine = *it;
            environment = engine->environment_;
            for (int i = 0; i < engine->stackSize_; i++) {
                Mark(engine->stack_[i]);
            }
        }
        for (u32 i = 0; i < environment->globalCount_; i++) { // All of the engines have the same environment
            Mark(environment->globals_[i]);
        }

        std::map<const char*, CollectedString<char>*>::iterator next;
        for (std::map<const char*, CollectedString<char>*>::iterator it = sStrings->begin();
             (next = it) != sStrings->end(); it = next) {
            ++next;
            CollectedString<char>* string = it->second;
            if (string->mark != sMark) {
                sStrings->erase(it);
                delete string;
            }
        }
        std::map<const wchar_t*, CollectedString<wchar_t>*>::iterator wideNext;
        for (std::map<const wchar_t*, CollectedString<wchar_t>*>::iterator it = sWStrings->begin();
             (wideNext = it) != sWStrings->end(); it = wideNext) {
            ++wideNext;
            CollectedString<wchar_t>* string = it->second;
            if (string->mark != sMark) {
                sWStrings->erase(it);
                delete string;
            }
        }
    }
}

} // namespace NPpu

namespace std {

typedef pair<const void* const, unsigned long> __shared_pair;
typedef __tree_deleter<__shared_pair, __map_compare<const void*, unsigned long, less<const void*>, true>,
                   allocator<__shared_pair> >
    __shared_tree;

// The same as the one of all trees. It is here only because the original has the functions that it uses, and its
// constants, in this place.
template <> inline pair<__shared_tree::iterator, bool> __shared_tree::insert(const __shared_pair& value) {
    node* previous;
    bool isLeft;
    bool isFirst;
    node_base* parent = find_leaf(value, previous, isLeft, isFirst);
    if (previous == NULL || compare()(previous->value_, value)) {
        return pair<iterator, bool>(iterator(insert_at(parent, isLeft, isFirst, value)), true);
    }
    return pair<iterator, bool>(iterator(previous), false);
}

} // namespace std

namespace NPpu {

#pragma c99 on // For the arrays with a size that is not constant
static inline std::wstring ToUnicode(const std::string& text) {
    s32 size;
    ENCConvertStringSjisToUnicode(NULL, &size, reinterpret_cast<const u8*>(text.c_str()), NULL);
    wchar_t buffer[size + 1];
    buffer[size] = L'\0';
    ENCConvertStringSjisToUnicode(reinterpret_cast<u16*>(buffer), &size, reinterpret_cast<const u8*>(text.c_str()),
                                  NULL);
    return std::wstring(buffer);
}

static inline std::string ToShiftJIS(const std::wstring& text) {
    s32 size;
    ENCConvertStringUnicodeToSjis(NULL, &size, reinterpret_cast<const u16*>(text.c_str()), NULL);
    char buffer[size + 1];
    buffer[size] = '\0';
    ENCConvertStringUnicodeToSjis(reinterpret_cast<u8*>(buffer), &size, reinterpret_cast<const u16*>(text.c_str()),
                                  NULL);
    return std::string(buffer);
}
#pragma c99 reset

} // namespace NPpu
