// The functions that the scripts use for the texts of the game
#include "game/script/NPpuVM.h"
#include "game/text/ArgumentFormatter.h"
#include "game/text/Locale.h"
#include "game/text/Message.h"

static std::wstring FormatArguments(NPpu::CEngine* engine, int count, const wchar_t* text);
static std::string FormatArguments(NPpu::CEngine* engine, int count, const char* text);

int GetScriptMessage(NPpu::CEngine* engine) {
    const wchar_t* defaultText = engine->PopWString();
    int message = engine->PopInt();
    engine->PushWString(GetMessageText(message, defaultText));
    return 0;
}

int GetScriptConsoleRegion(NPpu::CEngine* engine) {
    engine->PushInt(GetConsoleRegion());
    return 0;
}

int GetScriptGameRegion(NPpu::CEngine* engine) {
    engine->PushInt(GetGameRegion());
    return 0;
}

int GetScriptConsoleLanguage(NPpu::CEngine* engine) {
    engine->PushInt(GetConsoleLanguage());
    return 0;
}

int GetScriptGameLanguage(NPpu::CEngine* engine) {
    engine->PushInt(GetGameLanguage());
    return 0;
}

int FormatScriptText(NPpu::CEngine* engine) {
    int count = engine->FetchArgumentCount();
    if (count == 0) {
        engine->PushNull();
        return 0;
    }
    NPpu::CValue text;
    engine->GetArgument(count - 1, text);
    if (text.IsString()) {
        const char* result = engine->AllocString(FormatArguments(engine, count - 1, engine->ToString(text)));
        engine->Drop(count);
        engine->PushString(result);
    } else if (text.IsWString()) {
        const wchar_t* result = engine->AllocWString(FormatArguments(engine, count - 1, engine->ToWString(text)));
        engine->Drop(count);
        engine->PushWString(result);
    } else {
        engine->Drop(count);
        engine->PushNull();
    }
    return 0;
}

static std::basic_string<wchar_t> FormatArguments(NPpu::CEngine* engine, int count, const wchar_t* text) {
    NIntl::basic_formatter<wchar_t> formatter(text);
    while (count > 0) {
        NPpu::CValue value;
        engine->GetArgument(count - 1, value);
        switch (value.type_) {
            case NPpu::Slice::TYPE_INT:
                formatter % value.ToInt();
                break;
            case NPpu::Slice::TYPE_FLOAT:
                formatter % value.ToFloat();
                break;
            case NPpu::Slice::TYPE_STRING:
            case NPpu::Slice::TYPE_STRING_POINTER:
                formatter % engine->ToString(value);
                break;
            case NPpu::Slice::TYPE_WSTRING:
            case NPpu::Slice::TYPE_WSTRING_POINTER:
                formatter % engine->ToWString(value);
                break;
            case NPpu::Slice::TYPE_FUNCTION:
                formatter % value.ToInt();
                break;
            case NPpu::Slice::TYPE_REFERENCE:
                formatter % reinterpret_cast<int>(value.ToReference());
                break;
            default:
                formatter % 0;
                break;
        }
        count--;
    }
    return formatter.str();
}

static std::basic_string<char> FormatArguments(NPpu::CEngine* engine, int count, const char* text) {
    NIntl::basic_formatter<char> formatter(text);
    while (count > 0) {
        NPpu::CValue value;
        engine->GetArgument(count - 1, value);
        switch (value.type_) {
            case NPpu::Slice::TYPE_INT:
                formatter % value.ToInt();
                break;
            case NPpu::Slice::TYPE_FLOAT:
                formatter % value.ToFloat();
                break;
            case NPpu::Slice::TYPE_STRING:
            case NPpu::Slice::TYPE_STRING_POINTER:
                formatter % engine->ToString(value);
                break;
            case NPpu::Slice::TYPE_WSTRING:
            case NPpu::Slice::TYPE_WSTRING_POINTER:
                formatter % engine->ToWString(value);
                break;
            case NPpu::Slice::TYPE_FUNCTION:
                formatter % value.ToInt();
                break;
            case NPpu::Slice::TYPE_REFERENCE:
                formatter % reinterpret_cast<int>(value.ToReference());
                break;
            default:
                formatter % 0;
                break;
        }
        count--;
    }
    return formatter.str();
}
