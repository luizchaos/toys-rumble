#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include <string>

#include "game/script/NPpuVM.h"
#include "revolution/os/OSAlloc.h"
#include "revolution/os/OSTime.h"

// The functions that all the scripts of the library can call, not only the ones of this game

using NPpu::CEngine;
using NPpu::CValue;

const int MAX_TEXT_LENGTH = 1024;

int GetThrownValue(CEngine* engine) {
    CValue value;
    engine->GetThrown(value);
    engine->Push(value);
    return CEngine::NATIVE_CONTINUE;
}

int Interrupt(CEngine* engine) {
    CValue value;
    engine->Pop(value);
    engine->Interrupt(value);
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}

int Yield(CEngine* engine) {
    engine->PushInt(0);
    return CEngine::NATIVE_YIELD;
}

int Exit(CEngine* engine) {
    engine->PopInt();
    engine->PushInt(0);
    return CEngine::NATIVE_STOP;
}

int GetThisObject(CEngine* engine) {
    CValue value;
    engine->GetThis(value);
    engine->Push(value);
    return CEngine::NATIVE_CONTINUE;
}

int ShowPPU(CEngine* engine) {
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}

int SetDebugLevel(CEngine* engine) {
    engine->PopInt();
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}

int SetInitialDebugLevel(CEngine* engine) {
    engine->PopInt();
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}

// Like sprintf, with the arguments of the current call. The first argument is the format.
std::wstring FormatArguments(CEngine* engine, int argumentCount, const wchar_t* text) {
    wchar_t format[MAX_TEXT_LENGTH];
    wchar_t buffer[MAX_TEXT_LENGTH];
    int argument = 1 - argumentCount;
    wchar_t* to = buffer;
    wchar_t* limit = buffer + MAX_TEXT_LENGTH;
    wchar_t* start; // Of a conversion, which goes to `swprintf` alone
    int size;
    wchar_t* from = format;
    wchar_t type;
    wcsncpy(format, text, MAX_TEXT_LENGTH);
    format[MAX_TEXT_LENGTH - 1] = L'\0';

    while (to < limit - 1 && *from != L'\0' && argument < 0) {
        if (*from != L'%') {
            *to++ = *from++;
            continue;
        }

        start = from;
        wchar_t* end = from + 1;
        size = 0;
        for (;;) {
            type = *end;
            if (type == L'\0') {
                goto copy_rest;
            }
            if (wcschr(L"hjlLqtz", type) != NULL) {
                size = type;
            }
            if (wcschr(L"%cCsSdiouxXfeEgGnp", type) != NULL) {
                break;
            }
            end++;
        }

        from = end + 1;
        wchar_t next = *from;
        int capacity = limit - to;
        *from = L'\0';

        CValue value;
        switch (type) {
        case L'%':
            swprintf(to, capacity, start);
            break;
        case L'c':
        case L'C':
        case L'd':
        case L'i':
        case L'o':
        case L'u':
        case L'x':
        case L'X':
            engine->GetArgument(-1 - argument++, value);
            swprintf(to, capacity, start, value.ToInt());
            break;
        case L'e':
        case L'E':
        case L'f':
        case L'g':
        case L'G':
            engine->GetArgument(-1 - argument++, value);
            swprintf(to, capacity, start, value.ToFloat());
            break;
        case L'S':
            size = L'l';
        case L's':
            engine->GetArgument(-1 - argument++, value);
            if (size == L'l') {
                swprintf(to, capacity, start, engine->ToWString(value));
            } else {
                swprintf(to, capacity, start, engine->ToString(value));
            }
            break;
        case L'p':
            engine->GetArgument(-1 - argument++, value);
            swprintf(to, capacity, start, value.ToReference());
            break;
        default:
            from = start;
            goto copy_rest;
        }

        to += wcslen(to);
        *from = next;
    }

copy_rest:
    while (to < limit - 1 && *from != L'\0') {
        if (*from == L'%' && from[1] == L'%') {
            from++;
        }
        *to++ = *from++;
    }
    *to = L'\0';
    return std::wstring(buffer);
}

std::string FormatArguments(CEngine* engine, int argumentCount, const char* text) {
    char format[MAX_TEXT_LENGTH];
    char buffer[MAX_TEXT_LENGTH];
    char type;
    int argument = 1 - argumentCount;
    char* to = buffer;
    char* limit = buffer + MAX_TEXT_LENGTH;
    char* from = format;
    strncpy(format, text, MAX_TEXT_LENGTH);
    format[MAX_TEXT_LENGTH - 1] = '\0';

    while (to < limit - 1 && *from != '\0' && argument < 0) {
        if (*from != '%') {
            *to++ = *from++;
            continue;
        }

        char* start = from;
        char* end = from + 1;
        int size = 0;
        for (;;) {
            type = *end;
            if (type == '\0') {
                goto copy_rest;
            }
            if (strchr("hjlLqtz", type) != NULL) {
                size = type;
            }
            if (strchr("%cCsSdiouxXfeEgGnp", type) != NULL) {
                break;
            }
            end++;
        }

        from = end + 1;
        char next = *from;
        int capacity = limit - to;
        *from = '\0';

        CValue value;
        switch (type) {
        case '%':
            snprintf(to, capacity, start);
            break;
        case 'c':
        case 'C':
        case 'd':
        case 'i':
        case 'o':
        case 'u':
        case 'x':
        case 'X':
            engine->GetArgument(-1 - argument++, value);
            snprintf(to, capacity, start, value.ToInt());
            break;
        case 'e':
        case 'E':
        case 'f':
        case 'g':
        case 'G':
            engine->GetArgument(-1 - argument++, value);
            snprintf(to, capacity, start, value.ToFloat());
            break;
        case 'S':
            size = 'l';
        case 's':
            engine->GetArgument(-1 - argument++, value);
            if (size == 'l') {
                snprintf(to, capacity, start, engine->ToWString(value));
            } else {
                snprintf(to, capacity, start, engine->ToString(value));
            }
            break;
        case 'p':
            engine->GetArgument(-1 - argument++, value);
            snprintf(to, capacity, start, value.ToReference());
            break;
        default:
            from = start;
            goto copy_rest;
        }

        to += strlen(to);
        *from = next;
    }

copy_rest:
    while (to < limit - 1 && *from != '\0') {
        if (*from == '%' && from[1] == '%') {
            from++;
        }
        *to++ = *from++;
    }
    *to = '\0';
    return std::string(buffer);
}

// The text goes nowhere in the final version of the game
int Printf(CEngine* engine) {
    int argumentCount = engine->Fetch();
    if (argumentCount > 0) {
        CValue format;
        engine->GetArgument(argumentCount - 1, format);
        if (format.IsWString()) {
            FormatArguments(engine, argumentCount, engine->ToWString(format));
        } else if (format.IsString()) {
            FormatArguments(engine, argumentCount, engine->ToString(format));
        }
        engine->Drop(argumentCount);
    }
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}

int Sprintf(CEngine* engine) {
    int argumentCount = engine->Fetch();
    if (argumentCount == 0) {
        engine->PushString("");
    } else {
        CValue format;
        engine->GetArgument(argumentCount - 1, format);
        if (format.IsWString()) {
            std::wstring text = FormatArguments(engine, argumentCount, engine->ToWString(format));
            engine->Drop(argumentCount);
            engine->PushWString(engine->AllocWString(text));
        } else if (format.IsString()) {
            std::string text = FormatArguments(engine, argumentCount, engine->ToString(format));
            engine->Drop(argumentCount);
            engine->PushString(engine->AllocString(text));
        } else {
            engine->Drop(argumentCount);
            engine->PushString("");
        }
    }
    return CEngine::NATIVE_CONTINUE;
}

int Sin(CEngine* engine) {
    engine->PushFloat(sin(engine->PopFloat()));
    return CEngine::NATIVE_CONTINUE;
}

int Cos(CEngine* engine) {
    engine->PushFloat(cos(engine->PopFloat()));
    return CEngine::NATIVE_CONTINUE;
}

int Atan(CEngine* engine) {
    engine->PushFloat(atan(engine->PopFloat()));
    return CEngine::NATIVE_CONTINUE;
}

int Log(CEngine* engine) {
    engine->PushFloat(log(engine->PopFloat()));
    return CEngine::NATIVE_CONTINUE;
}

int Exp(CEngine* engine) {
    engine->PushFloat(exp(engine->PopFloat()));
    return CEngine::NATIVE_CONTINUE;
}

int Sqrt(CEngine* engine) {
    engine->PushFloat(sqrt(engine->PopFloat()));
    return CEngine::NATIVE_CONTINUE;
}

int CreateTimer(CEngine* engine) {
    OSTime* timer = static_cast<OSTime*>(OSAlloc(sizeof(OSTime)));
    engine->PushInt(reinterpret_cast<int>(timer));
    return CEngine::NATIVE_CONTINUE;
}

int ResetTimer(CEngine* engine) {
    OSTime* timer = reinterpret_cast<OSTime*>(engine->PopInt());
    *timer = OSGetTime();
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}

int GetTime(CEngine* engine) {
    OSTime* timer = reinterpret_cast<OSTime*>(engine->PopInt());
    OSTime elapsed = OSGetTime() - *timer;
    engine->PushInt(OSTicksToMicroseconds(elapsed));
    return CEngine::NATIVE_CONTINUE;
}

int GetPlatform(CEngine* engine) {
    engine->PushInt(3);
    return CEngine::NATIVE_CONTINUE;
}

int ParseInt(CEngine* engine) {
    CValue value;
    engine->Pop(value);
    switch (value.type_) {
    case CValue::TYPE_INT:
        engine->Push(value);
        break;
    case CValue::TYPE_FLOAT:
        engine->PushInt(value.ToInt());
        break;
    case CValue::TYPE_STRING:
    case CValue::TYPE_STRING_POINTER:
        engine->PushInt(engine->ParseInt(value));
        break;
    case CValue::TYPE_WSTRING:
    case CValue::TYPE_WSTRING_POINTER:
        engine->PushInt(engine->ParseWInt(value));
        break;
    default:
        engine->PushInt(0);
        break;
    }
    return CEngine::NATIVE_CONTINUE;
}

int ParseReal(CEngine* engine) {
    CValue value;
    engine->Pop(value);
    switch (value.type_) {
    case CValue::TYPE_INT:
        engine->PushFloat(value.ToFloat());
        break;
    case CValue::TYPE_FLOAT:
        engine->Push(value);
        break;
    case CValue::TYPE_STRING:
    case CValue::TYPE_STRING_POINTER:
        engine->PushFloat(strtof(engine->ToString(value), NULL));
        break;
    case CValue::TYPE_WSTRING:
    case CValue::TYPE_WSTRING_POINTER:
        engine->PushFloat(wcstof(engine->ToWString(value), NULL));
        break;
    default:
        engine->PushInt(0);
        break;
    }
    return CEngine::NATIVE_CONTINUE;
}

// Joins the arguments. The first one chooses the type of the text.
int String(CEngine* engine) {
    int argumentCount = engine->Fetch();
    if (argumentCount < 1) {
        engine->PushString("");
        return CEngine::NATIVE_CONTINUE;
    }

    CValue value;
    engine->GetArgument(argumentCount - 1, value);
    if (value.IsString()) {
        std::string text(engine->ToString(value));
        for (int i = argumentCount - 2; i >= 0; i--) {
            engine->GetArgument(i, value);
            text = text + engine->ToStdString(value);
        }
        engine->Drop(argumentCount);
        engine->PushString(engine->AllocString(text));
    } else if (value.IsWString()) {
        std::wstring text(engine->ToWString(value));
        for (int i = argumentCount - 2; i >= 0; i--) {
            engine->GetArgument(i, value);
            text = text + engine->ToStdWString(value);
        }
        engine->Drop(argumentCount);
        engine->PushWString(engine->AllocWString(text));
    } else {
        engine->Drop(argumentCount);
        engine->PushString("");
    }
    return CEngine::NATIVE_CONTINUE;
}

int GC(CEngine* engine) {
    CEngine::CollectGarbage(engine->PopInt(), 0);
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}

// Showed the arguments. The final version only reads them, and never ends if a text is not empty.
int Dump(CEngine* engine) {
    int argumentCount = engine->Fetch();
    for (int i = argumentCount - 1; i >= 0; i--) {
        const char* text;
        const wchar_t* wideText;
        CValue value;
        engine->GetArgument(i, value);
        switch (value.type_) {
        case CValue::TYPE_INT:
            value.ToInt();
            break;
        case CValue::TYPE_FLOAT:
            value.ToFloat();
            break;
        case CValue::TYPE_STRING:
            text = engine->ToString(value);
            break;
        case CValue::TYPE_STRING_POINTER:
            text = engine->ToString(value);
            break;
        case CValue::TYPE_WSTRING:
            wideText = engine->ToWString(value);
            break;
        case CValue::TYPE_WSTRING_POINTER:
            wideText = engine->ToWString(value);
            break;
        }

        switch (value.type_) {
        case CValue::TYPE_STRING:
        case CValue::TYPE_STRING_POINTER:
            if (text != NULL) {
                while (static_cast<u8>(*text) != 0) {
                }
            }
            break;
        case CValue::TYPE_WSTRING:
        case CValue::TYPE_WSTRING_POINTER:
            if (wideText != NULL) {
                while (*wideText != L'\0') {
                }
            }
            break;
        }
    }
    engine->Drop(argumentCount);
    engine->PushInt(0);
    return CEngine::NATIVE_CONTINUE;
}
