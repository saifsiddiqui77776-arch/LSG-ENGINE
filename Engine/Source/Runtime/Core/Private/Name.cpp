#include "Name.h"

#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>

namespace {

char FoldChar(char Ch) {
    return (Ch >= 'A' && Ch <= 'Z') ? static_cast<char>(Ch - 'A' + 'a') : Ch;
}

std::string Fold(const char* Str) {
    std::string Out(Str);
    for (char& Ch : Out) {
        Ch = FoldChar(Ch);
    }
    return Out;
}

/** Global name table. Index 0 is always "None". */
struct FNameTable {
    std::mutex Mutex;
    std::deque<std::string> Display;  // deque: element addresses stay valid when it grows
    std::unordered_map<std::string, int32> Lookup;  // key = case-folded spelling

    FNameTable() {
        Display.emplace_back("None");
        Lookup.emplace("none", 0);
    }
};

FNameTable& GetTable() {
    static FNameTable Table;
    return Table;
}

}  // namespace

LName::LName(const char* Str) {
    if (Str == nullptr || Str[0] == '\0') {
        return;
    }
    const std::string Key = Fold(Str);
    FNameTable& Table = GetTable();
    std::lock_guard<std::mutex> Lock(Table.Mutex);
    const auto Found = Table.Lookup.find(Key);
    if (Found != Table.Lookup.end()) {
        Index = Found->second;
        return;
    }
    const int32 NewIndex = static_cast<int32>(Table.Display.size());
    Table.Display.emplace_back(Str);
    Table.Lookup.emplace(Key, NewIndex);
    Index = NewIndex;
}

LString LName::ToString() const {
    return LString(GetPlainCString());
}

const char* LName::GetPlainCString() const {
    FNameTable& Table = GetTable();
    std::lock_guard<std::mutex> Lock(Table.Mutex);
    check(Index >= 0 && static_cast<std::size_t>(Index) < Table.Display.size());
    return Table.Display[static_cast<std::size_t>(Index)].c_str();
}

bool LName::LexicalLess(const LName& Other) const {
    if (Index == Other.Index) {
        return false;
    }
    return Fold(GetPlainCString()) < Fold(Other.GetPlainCString());
}

int32 LName::GetNumNames() {
    FNameTable& Table = GetTable();
    std::lock_guard<std::mutex> Lock(Table.Mutex);
    return static_cast<int32>(Table.Display.size());
}
