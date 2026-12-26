#include "game/script/CValueTable.h"

CValueTable::CValueTable() : rowCount_(0), columnCount_(0) {}

CValueTable::~CValueTable() {}

void CValueTable::Clear() {
    std::vector<NPpu::CValue> noValues;
    values_.swap(noValues);
    std::set<std::string> noTexts;
    texts_.swap(noTexts);
    std::set<std::wstring> noWideTexts;
    wideTexts_.swap(noWideTexts);
    rowCount_ = 0;
    columnCount_ = 0;
}

// The original calls every inline function in these two
#pragma dont_inline on

void CValueTable::SetSize(int rowCount, int columnCount) {
    rowCount_ = rowCount;
    columnCount_ = columnCount;
    values_.resize((rowCount + 1) * columnCount);
    texts_.clear();
    wideTexts_.clear();
}

void CValueTable::Set(int row, int column, const NPpu::CValue& value, const NPpu::CEngine* engine) {
    int index = GetIndex(row, column);
    if (value.IsWString()) {
        GetAt(index).SetWStringPointer(KeepText(engine->ToWString(value)));
    } else if (value.IsString()) {
        GetAt(index).SetStringPointer(KeepText(engine->ToString(value)));
    } else {
        GetAt(index) = value;
    }
}

#pragma dont_inline reset

NPpu::CValue& CValueTable::GetAt(int index) {
    return values_[index];
}

NPpu::CValue* CValueTable::Get(int row, int column) {
    return &values_[GetIndex(row, column)];
}

int CValueTable::GetIndex(int row, int column) const {
    return (row + 1) * columnCount_ + column;
}

const char* CValueTable::KeepText(const char* text) {
    std::string key(text);
    std::set<std::string>::iterator found = texts_.find(key);
    if (found == texts_.end()) {
        found = texts_.insert(key).first;
    }
    return found->c_str();
}

const wchar_t* CValueTable::KeepText(const wchar_t* text) {
    std::wstring key(text);
    std::set<std::wstring>::iterator found = wideTexts_.find(key);
    if (found == wideTexts_.end()) {
        found = wideTexts_.insert(key).first;
    }
    return found->c_str();
}
