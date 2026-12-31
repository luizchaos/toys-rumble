#ifndef GAME_SCRIPT_CVALUETABLE_H
#define GAME_SCRIPT_CVALUETABLE_H

#include "game/script/NPpuVM.h"
#include <set>
#include <string>
#include <vector>

// A table of values from a script. The row -1 has the names of the columns.
class CValueTable {
public:
    CValueTable();
    ~CValueTable();

    void Clear();
    void SetSize(int rowCount, int columnCount);

    // Keeps a copy of the texts, so the table is valid after the script ends
    void Set(int row, int column, const NPpu::CValue& value, const NPpu::CEngine* engine);
    NPpu::CValue* Get(int row, int column);
    int GetRowCount() const { return rowCount_; }
    int GetColumnCount() const { return columnCount_; }

private:
    NPpu::CValue& GetAt(int index);
    int GetIndex(int row, int column) const;
    const char* KeepText(const char* text);
    const wchar_t* KeepText(const wchar_t* text);

    std::vector<NPpu::CValue> values_;
    std::set<std::string> texts_;
    std::set<std::wstring> wideTexts_;
    int rowCount_;
    int columnCount_;
};

#endif
