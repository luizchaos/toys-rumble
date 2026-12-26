#include "game/text/ArgumentFormatter.h"
#include "game/text/Format.h"

namespace NIntl {

// `standard` is the format when there is no other
#define ADD_ARGUMENT(standard)                                                                                        \
    arguments_.push_back(FormatString(nextFormat_.size() != 0 ? nextFormat_.c_str() : standard, value));               \
    hasResult_ = false;                                                                                                \
    nextFormat_.clear();                                                                                               \
    return *this

template <> basic_formatter<char>& basic_formatter<char>::operator%(const int& value) {
    ADD_ARGUMENT("%d");
}

template <> basic_formatter<char>& basic_formatter<char>::operator%(const float& value) {
    ADD_ARGUMENT("%f");
}

template <> basic_formatter<char>& basic_formatter<char>::operator%(const char* value) {
    ADD_ARGUMENT("%s");
}

template <> basic_formatter<char>& basic_formatter<char>::operator%(const wchar_t* value) {
    ADD_ARGUMENT("%ls");
}

template <> basic_formatter<wchar_t>& basic_formatter<wchar_t>::operator%(const int& value) {
    ADD_ARGUMENT(L"%d");
}

template <> basic_formatter<wchar_t>& basic_formatter<wchar_t>::operator%(const unsigned long& value) {
    ADD_ARGUMENT(L"%lu");
}

template <> basic_formatter<wchar_t>& basic_formatter<wchar_t>::operator%(const float& value) {
    ADD_ARGUMENT(L"%f");
}

template <> basic_formatter<wchar_t>& basic_formatter<wchar_t>::operator%(const char* value) {
    ADD_ARGUMENT(L"%s");
}

template <> basic_formatter<wchar_t>& basic_formatter<wchar_t>::operator%(const wchar_t* value) {
    ADD_ARGUMENT(L"%ls");
}

} // namespace NIntl
