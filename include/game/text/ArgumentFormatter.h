#ifndef GAME_TEXT_ARGUMENTFORMATTER_H
#define GAME_TEXT_ARGUMENTFORMATTER_H

#include <ctype.h>
#include <string>
#include <vector>

namespace NIntl {

// Puts arguments in the places {1} to {9} of a text, so a translation can change their order.
// Example: basic_formatter<wchar_t>(text) % name % 5
template <typename C> class basic_formatter {
public:
    class InvalidFormatException {};
    class TooFewArgsException {};
    class TooManyArgsException {};

    explicit basic_formatter(const C* text) : text_(text), hasResult_(false) {}

    basic_formatter& operator%(const int& value);
    basic_formatter& operator%(const unsigned long& value);
    basic_formatter& operator%(const float& value);
    basic_formatter& operator%(const char* value);
    basic_formatter& operator%(const wchar_t* value);

    basic_formatter& SetNextFormat(const C* format) {
        nextFormat_ = format;
        return *this;
    }

    const std::basic_string<C>& str() {
        if (!hasResult_) {
            Format();
        }
        return result_;
    }
    const C* c_str() { return str().c_str(); }

private:
    void Format() {
        result_.clear();
        hasResult_ = false;
        unsigned long lastPlace = 0;
        for (unsigned long i = 0; i < text_.size(); i++) {
            int c = text_[i];
            if (c == '{') {
                if (!(i + 2 < text_.size() && isdigit(text_[i + 1]) && text_[i + 2] == '}')) {
                    throw InvalidFormatException();
                } else {
                    unsigned long place = text_[i + 1] - '0';
                    if (place < 1) {
                        throw InvalidFormatException();
                    }
                    if (lastPlace < place) {
                        lastPlace = place;
                    }
                    if (place >= 1 && place <= arguments_.size()) {
                        result_ += arguments_[place - 1];
                    } else {
                        throw TooFewArgsException();
                    }
                    i += 2;
                }
            } else {
                result_ += static_cast<C>(c);
            }
        }
        hasResult_ = true;
        if (lastPlace < arguments_.size()) {
            throw TooManyArgsException();
        }
    }

    std::basic_string<C> text_;
    std::vector<std::basic_string<C> > arguments_;
    std::basic_string<C> nextFormat_; // Of printf, for the next argument only
    std::basic_string<C> result_;
    bool hasResult_;
};

// The text with the argument in its place
template <typename A> std::wstring FormatMessage(const wchar_t* format, const A& argument) {
    basic_formatter<wchar_t> formatter(format);
    return (formatter % argument).str();
}

} // namespace NIntl

#endif
