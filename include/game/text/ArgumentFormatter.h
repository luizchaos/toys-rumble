#ifndef GAME_TEXT_ARGUMENTFORMATTER_H
#define GAME_TEXT_ARGUMENTFORMATTER_H

#include <string>
#include <vector>

namespace NIntl {

// Puts arguments in the places {1} to {9} of a text, so a translation can change their order.
// Example: basic_formatter<wchar_t>(text) % name % 5
template <typename C> class basic_formatter {
public:
    explicit basic_formatter(const C* text) : text_(text), hasResult_(false) {}

    basic_formatter& operator%(const int& value);
    basic_formatter& operator%(const unsigned long& value);
    basic_formatter& operator%(const float& value);
    basic_formatter& operator%(const char* value);
    basic_formatter& operator%(const wchar_t* value);

private:
    std::basic_string<C> text_;
    std::vector<std::basic_string<C> > arguments_;
    std::basic_string<C> nextFormat_; // Of printf, for the next argument only
    std::basic_string<C> result_;
    bool hasResult_;
};

} // namespace NIntl

#endif
