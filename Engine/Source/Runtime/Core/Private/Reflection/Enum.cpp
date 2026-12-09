#include "Reflection/Enum.h"

#include <string>

#include "Reflection/Property.h"

bool LEnum::AddEntry(LName Name, int64 Value, const LString& DisplayName) {
    if (Name.IsNone() || NameToIndex.find(Name.GetComparisonIndex()) != NameToIndex.end()) {
        return false;
    }
    if (bFlags && Value < 0) {
        return false;
    }
    NameToIndex.emplace(Name.GetComparisonIndex(), static_cast<int32>(Entries.size()));
    FEnumEntry Entry;
    Entry.Name = Name;
    Entry.Value = Value;
    Entry.DisplayName = DisplayName;
    Entries.push_back(Entry);
    if (bFlags) {
        FlagsMask |= static_cast<uint64>(Value);
    }
    return true;
}

int32 LEnum::GetIndexByName(LName Name) const {
    const auto It = NameToIndex.find(Name.GetComparisonIndex());
    return It == NameToIndex.end() ? INDEX_NONE : It->second;
}

int32 LEnum::GetIndexByValue(int64 Value) const {
    for (std::size_t i = 0; i < Entries.size(); ++i) {
        if (Entries[i].Value == Value) {
            return static_cast<int32>(i);
        }
    }
    return INDEX_NONE;
}

bool LEnum::TryGetValueByName(LName Name, int64& OutValue) const {
    const int32 Index = GetIndexByName(Name);
    if (Index == INDEX_NONE) {
        return false;
    }
    OutValue = Entries[static_cast<std::size_t>(Index)].Value;
    return true;
}

LName LEnum::GetNameByValue(int64 Value) const {
    const int32 Index = GetIndexByValue(Value);
    return Index == INDEX_NONE ? LName() : Entries[static_cast<std::size_t>(Index)].Name;
}

LString LEnum::GetDisplayNameByIndex(int32 Index) const {
    if (!IsValidIndex(Index)) {
        return LString();
    }
    const FEnumEntry& Entry = Entries[static_cast<std::size_t>(Index)];
    return Entry.DisplayName.IsEmpty() ? Entry.Name.ToString() : Entry.DisplayName;
}

bool LEnum::IsValidValue(int64 Value) const {
    if (!bFlags) {
        return GetIndexByValue(Value) != INDEX_NONE;
    }
    return Value >= 0 && (static_cast<uint64>(Value) & ~FlagsMask) == 0;
}

LString LEnum::ValueToString(int64 Value) const {
    if (!bFlags) {
        const int32 Index = GetIndexByValue(Value);
        return Index != INDEX_NONE ? Entries[static_cast<std::size_t>(Index)].Name.ToString()
                                   : LString::FromInt(Value);
    }
    if (Value == 0) {
        const int32 Zero = GetIndexByValue(0);
        return Zero != INDEX_NONE ? Entries[static_cast<std::size_t>(Zero)].Name.ToString()
                                  : LString("0");
    }
    if (Value < 0) {
        return LString::FromInt(Value);
    }
    uint64 Remaining = static_cast<uint64>(Value);
    LString Result;
    for (const FEnumEntry& Entry : Entries) {
        const uint64 Bits = static_cast<uint64>(Entry.Value);
        if (Bits != 0 && (Remaining & Bits) == Bits) {
            if (!Result.IsEmpty()) {
                Result += "|";
            }
            Result += Entry.Name.ToString();
            Remaining &= ~Bits;
        }
    }
    if (Remaining != 0) {
        return LString::FromInt(Value);
    }
    return Result;
}

bool LEnum::TryParseValue(const LString& Text, int64& OutValue) const {
    const std::string Trimmed = LSG::ReflectionText::Trim(std::string(*Text));
    if (Trimmed.empty()) {
        return false;
    }

    auto ParseToken = [this](const std::string& Token, int64& OutToken) -> bool {
        if (Token.empty()) {
            return false;
        }
        const int32 Index = GetIndexByName(LName(Token.c_str()));
        if (Index != INDEX_NONE) {
            OutToken = Entries[static_cast<std::size_t>(Index)].Value;
            return true;
        }
        int64 Number = 0;
        if (!LSG::ReflectionText::ParseInt(Token, Number) || !IsValidValue(Number)) {
            return false;
        }
        OutToken = Number;
        return true;
    };

    if (!bFlags) {
        return ParseToken(Trimmed, OutValue);
    }

    int64 Combined = 0;
    std::size_t Start = 0;
    while (true) {
        const std::size_t Bar = Trimmed.find('|', Start);
        const std::string Token = LSG::ReflectionText::Trim(
            Trimmed.substr(Start, Bar == std::string::npos ? std::string::npos : Bar - Start));
        int64 Value = 0;
        if (!ParseToken(Token, Value)) {
            return false;
        }
        Combined |= Value;
        if (Bar == std::string::npos) {
            break;
        }
        Start = Bar + 1;
    }
    OutValue = Combined;
    return true;
}
