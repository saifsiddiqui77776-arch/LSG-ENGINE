#include "Reflection/Property.h"

#include <cctype>
#include <charconv>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Assert.h"
#include "Objects/Object.h"
#include "Reflection/Enum.h"
#include "Reflection/Struct.h"

namespace LSG::ReflectionText {
namespace {
bool EqualsNoCase(const std::string& A, const std::string& B) {
    if (A.size() != B.size()) {
        return false;
    }
    for (std::size_t i = 0; i < A.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(A[i])) != std::tolower(static_cast<unsigned char>(B[i]))) {
            return false;
        }
    }
    return true;
}
}  // namespace

std::string Trim(const std::string& In) {
    std::size_t Begin = 0;
    std::size_t End = In.size();
    while (Begin < End && std::isspace(static_cast<unsigned char>(In[Begin])) != 0) {
        ++Begin;
    }
    while (End > Begin && std::isspace(static_cast<unsigned char>(In[End - 1])) != 0) {
        --End;
    }
    return In.substr(Begin, End - Begin);
}

std::string FormatInt(int64 Value) {
    return std::to_string(static_cast<long long>(Value));
}

std::string FormatUInt(uint64 Value) {
    return std::to_string(static_cast<unsigned long long>(Value));
}

std::string FormatFloat(float Value) {
    char Buffer[64];
    std::snprintf(Buffer, sizeof(Buffer), "%.9g", static_cast<double>(Value));
    return std::string(Buffer);
}

std::string FormatDouble(double Value) {
    char Buffer[64];
    std::snprintf(Buffer, sizeof(Buffer), "%.17g", Value);
    return std::string(Buffer);
}

bool ParseInt(const std::string& Text, int64& Out) {
    const std::string S = Trim(Text);
    if (S.empty()) {
        return false;
    }
    char* End = nullptr;
    errno = 0;
    const long long Value = std::strtoll(S.c_str(), &End, 10);
    if (errno == ERANGE || End == nullptr || *End != '\0') {
        return false;
    }
    Out = static_cast<int64>(Value);
    return true;
}

bool ParseUInt(const std::string& Text, uint64& Out) {
    const std::string S = Trim(Text);
    if (S.empty() || S[0] == '-') {
        return false;
    }
    char* End = nullptr;
    errno = 0;
    const unsigned long long Value = std::strtoull(S.c_str(), &End, 10);
    if (errno == ERANGE || End == nullptr || *End != '\0') {
        return false;
    }
    Out = static_cast<uint64>(Value);
    return true;
}

bool ParseDouble(const std::string& Text, double& Out) {
    const std::string S = Trim(Text);
    if (S.empty()) {
        return false;
    }
    char* End = nullptr;
    const double Value = std::strtod(S.c_str(), &End);
    if (End == nullptr || *End != '\0') {
        return false;
    }
    Out = Value;
    return true;
}

bool ParseBool(const std::string& Text, bool& Out) {
    const std::string S = Trim(Text);
    if (EqualsNoCase(S, "true") || S == "1" || EqualsNoCase(S, "yes") || EqualsNoCase(S, "on")) {
        Out = true;
        return true;
    }
    if (EqualsNoCase(S, "false") || S == "0" || EqualsNoCase(S, "no") || EqualsNoCase(S, "off")) {
        Out = false;
        return true;
    }
    return false;
}

std::string Quote(const std::string& In) {
    std::string Out;
    Out.reserve(In.size() + 2);
    Out.push_back('"');
    for (const char Ch : In) {
        switch (Ch) {
            case '"':
                Out += "\\\"";
                break;
            case '\\':
                Out += "\\\\";
                break;
            case '\n':
                Out += "\\n";
                break;
            case '\r':
                Out += "\\r";
                break;
            case '\t':
                Out += "\\t";
                break;
            default:
                Out.push_back(Ch);
                break;
        }
    }
    Out.push_back('"');
    return Out;
}

bool Unquote(const std::string& In, std::string& Out) {
    if (In.size() < 2 || In.front() != '"' || In.back() != '"') {
        return false;
    }
    std::string Result;
    for (std::size_t i = 1; i + 1 < In.size(); ++i) {
        const char Ch = In[i];
        if (Ch == '\\') {
            ++i;
            if (i + 1 >= In.size()) {
                return false;
            }
            switch (In[i]) {
                case '"':
                    Result.push_back('"');
                    break;
                case '\\':
                    Result.push_back('\\');
                    break;
                case 'n':
                    Result.push_back('\n');
                    break;
                case 'r':
                    Result.push_back('\r');
                    break;
                case 't':
                    Result.push_back('\t');
                    break;
                default:
                    return false;
            }
        } else if (Ch == '"') {
            return false;
        } else {
            Result.push_back(Ch);
        }
    }
    Out = Result;
    return true;
}

bool StripParens(const std::string& Text, std::string& Inner) {
    const std::string T = Trim(Text);
    if (T.size() < 2 || T.front() != '(' || T.back() != ')') {
        return false;
    }
    int32 Depth = 0;
    bool bInQuote = false;
    for (std::size_t i = 0; i < T.size(); ++i) {
        const char Ch = T[i];
        if (bInQuote) {
            if (Ch == '\\') {
                ++i;
            } else if (Ch == '"') {
                bInQuote = false;
            }
            continue;
        }
        if (Ch == '"') {
            bInQuote = true;
        } else if (Ch == '(') {
            ++Depth;
        } else if (Ch == ')') {
            --Depth;
            if (Depth < 0 || (Depth == 0 && i + 1 != T.size())) {
                return false;
            }
        }
    }
    if (Depth != 0 || bInQuote) {
        return false;
    }
    Inner = T.substr(1, T.size() - 2);
    return true;
}

bool SplitTopLevel(const std::string& Text, std::vector<std::string>& OutParts) {
    OutParts.clear();
    const std::string T = Trim(Text);
    if (T.empty()) {
        return true;
    }
    int32 Depth = 0;
    bool bInQuote = false;
    std::string Current;
    for (std::size_t i = 0; i < T.size(); ++i) {
        const char Ch = T[i];
        if (bInQuote) {
            Current.push_back(Ch);
            if (Ch == '\\' && i + 1 < T.size()) {
                ++i;
                Current.push_back(T[i]);
            } else if (Ch == '"') {
                bInQuote = false;
            }
            continue;
        }
        if (Ch == '"') {
            bInQuote = true;
        } else if (Ch == '(') {
            ++Depth;
        } else if (Ch == ')') {
            --Depth;
            if (Depth < 0) {
                return false;
            }
        } else if (Ch == ',' && Depth == 0) {
            OutParts.push_back(Trim(Current));
            Current.clear();
            continue;
        }
        Current.push_back(Ch);
    }
    if (bInQuote || Depth != 0) {
        return false;
    }
    OutParts.push_back(Trim(Current));
    return true;
}

bool SplitKeyValue(const std::string& Part, std::string& Key, std::string& Value) {
    const std::size_t Equals = Part.find('=');
    if (Equals == std::string::npos) {
        return false;
    }
    Key = Trim(Part.substr(0, Equals));
    Value = Trim(Part.substr(Equals + 1));
    return !Key.empty() && !Value.empty();
}

std::string FormatComponents(const char* const* Keys, const double* Values, int32 Count, bool bInteger) {
    std::string Out = "(";
    for (int32 i = 0; i < Count; ++i) {
        if (i > 0) {
            Out += ",";
        }
        Out += Keys[i];
        Out += "=";
        if (bInteger) {
            Out += FormatInt(static_cast<int64>(Values[i]));
        } else {
            Out += FormatFloat(static_cast<float>(Values[i]));
        }
    }
    Out += ")";
    return Out;
}

bool ParseComponents(const std::string& Text, const char* const* Keys, double* Values, int32 Count) {
    std::string Content;
    std::vector<std::string> Parts;
    if (!StripParens(Text, Content) || !SplitTopLevel(Content, Parts)) {
        return false;
    }
    std::vector<bool> Seen(static_cast<std::size_t>(Count), false);
    for (const std::string& Part : Parts) {
        std::string Key;
        std::string Value;
        if (!SplitKeyValue(Part, Key, Value)) {
            return false;
        }
        int32 Found = -1;
        for (int32 i = 0; i < Count; ++i) {
            if (EqualsNoCase(Key, Keys[i])) {
                Found = i;
                break;
            }
        }
        if (Found < 0 || Seen[static_cast<std::size_t>(Found)]) {
            return false;
        }
        Seen[static_cast<std::size_t>(Found)] = true;
        if (!ParseDouble(Value, Values[Found])) {
            return false;
        }
    }
    return true;
}
}  // namespace LSG::ReflectionText

const char* GetPropertyTypeName(EPropertyType Type) {
    switch (Type) {
        case EPropertyType::Bool: return "Bool";
        case EPropertyType::Int8: return "Int8";
        case EPropertyType::Int16: return "Int16";
        case EPropertyType::Int32: return "Int32";
        case EPropertyType::Int64: return "Int64";
        case EPropertyType::UInt8: return "UInt8";
        case EPropertyType::UInt16: return "UInt16";
        case EPropertyType::UInt32: return "UInt32";
        case EPropertyType::UInt64: return "UInt64";
        case EPropertyType::Float: return "Float";
        case EPropertyType::Double: return "Double";
        case EPropertyType::String: return "String";
        case EPropertyType::Name: return "Name";
        case EPropertyType::Vector: return "Vector";
        case EPropertyType::Vector2D: return "Vector2D";
        case EPropertyType::Rotator: return "Rotator";
        case EPropertyType::Quat: return "Quat";
        case EPropertyType::Color: return "Color";
        case EPropertyType::LinearColor: return "LinearColor";
        case EPropertyType::Enum: return "Enum";
        case EPropertyType::Struct: return "Struct";
        case EPropertyType::Object: return "Object";
        case EPropertyType::Array: return "Array";
    }
    return "Unknown";
}

// ---------------------------------------------------------------------------
// FProperty metadata
// ---------------------------------------------------------------------------

void FProperty::SetMetaData(LName Key, const LString& Value) {
    for (std::pair<LName, LString>& Entry : MetaData) {
        if (Entry.first == Key) {
            Entry.second = Value;
            return;
        }
    }
    MetaData.emplace_back(Key, Value);
}

LString FProperty::GetCategory() const {
    const LString Value = GetMetaData(LName("Category"));
    return Value.IsEmpty() ? LString("Default") : Value;
}

LString FProperty::GetDisplayName() const {
    const LString Value = GetMetaData(LName("DisplayName"));
    return Value.IsEmpty() ? GetName().ToString() : Value;
}

LString FProperty::GetTooltip() const { return GetMetaData(LName("Tooltip")); }

namespace {
bool ReadClamp(const FProperty& Property, const char* Key, double& OutValue) {
    const LString Text = Property.GetMetaData(LName(Key));
    double Value = 0;
    const auto Result = std::from_chars(*Text, *Text + Text.Len(), Value);
    if (Result.ec != std::errc{} || Result.ptr != *Text + Text.Len() || !std::isfinite(Value)) { return false; }
    OutValue = Value;
    return true;
}
}  // namespace

bool FProperty::GetClampMin(double& OutValue) const { return ReadClamp(*this, "ClampMin", OutValue); }
bool FProperty::GetClampMax(double& OutValue) const { return ReadClamp(*this, "ClampMax", OutValue); }

bool FProperty::HasMetaData(LName Key) const {
    for (const std::pair<LName, LString>& Entry : MetaData) {
        if (Entry.first == Key) {
            return true;
        }
    }
    return false;
}

LString FProperty::GetMetaData(LName Key) const {
    for (const std::pair<LName, LString>& Entry : MetaData) {
        if (Entry.first == Key) {
            return Entry.second;
        }
    }
    return LString();
}

// ---------------------------------------------------------------------------
// FEnumProperty
// ---------------------------------------------------------------------------

namespace {
template <typename T>
int64 ReadInteger(const void* Source) {
    T Value;
    std::memcpy(&Value, Source, sizeof(T));
    return static_cast<int64>(Value);
}

template <typename T>
void WriteInteger(void* Dest, int64 Value) {
    const T Converted = static_cast<T>(Value);
    std::memcpy(Dest, &Converted, sizeof(T));
}
}  // namespace

FEnumProperty::FEnumProperty(LName InName, int32 InOffset, int32 InUnderlyingSize, bool bInUnderlyingSigned,
                             const LEnum* InEnum, EPropertyFlags InFlags)
    : FProperty(InName, EPropertyType::Enum, InOffset, InUnderlyingSize, InUnderlyingSize, InFlags),
      Enum(InEnum),
      bUnderlyingSigned(bInUnderlyingSigned) {
    check(InEnum != nullptr);
    check(InUnderlyingSize == 1 || InUnderlyingSize == 2 || InUnderlyingSize == 4 || InUnderlyingSize == 8);
}

bool FEnumProperty::IsValueRepresentable(int64 Value) const {
    const int32 Bytes = GetSize();
    if (Bytes >= 8) {
        return bUnderlyingSigned || Value >= 0;
    }
    const int32 Bits = Bytes * 8;
    const int64 One = 1;
    if (bUnderlyingSigned) {
        const int64 Min = -(One << (Bits - 1));
        const int64 Max = (One << (Bits - 1)) - 1;
        return Value >= Min && Value <= Max;
    }
    return Value >= 0 && Value <= (One << Bits) - 1;
}

LString FEnumProperty::GetBinaryTypeName() const {
    return "Enum:" + Enum->GetNameString();
}

bool FEnumProperty::WriteBinary(FBinaryWriter& Writer, const void* Value) const {
    const int64 Number = ReadValue(Value);
    if (!IsValueRepresentable(Number)) { return Writer.Fail("Unrepresentable archive enum value"); }
    return Writer.Write(Number);
}

bool FEnumProperty::ReadBinary(FBinaryReader& Reader, void* Value) const {
    int64 Number = 0;
    if (!Reader.Read(Number)) { return false; }
    if (!IsValueRepresentable(Number)) { return Reader.Fail("Unrepresentable archive enum value"); }
    WriteValue(Value, Number);
    return true;
}

int64 FEnumProperty::ReadValue(const void* ValuePtr) const {
    switch (GetSize()) {
        case 1:
            return bUnderlyingSigned ? ReadInteger<int8>(ValuePtr) : ReadInteger<uint8>(ValuePtr);
        case 2:
            return bUnderlyingSigned ? ReadInteger<int16>(ValuePtr) : ReadInteger<uint16>(ValuePtr);
        case 4:
            return bUnderlyingSigned ? ReadInteger<int32>(ValuePtr) : ReadInteger<uint32>(ValuePtr);
        default:
            return ReadInteger<int64>(ValuePtr);
    }
}

void FEnumProperty::WriteValue(void* ValuePtr, int64 Value) const {
    switch (GetSize()) {
        case 1:
            WriteInteger<uint8>(ValuePtr, Value);
            break;
        case 2:
            WriteInteger<uint16>(ValuePtr, Value);
            break;
        case 4:
            WriteInteger<uint32>(ValuePtr, Value);
            break;
        default:
            WriteInteger<int64>(ValuePtr, Value);
            break;
    }
}

std::string FEnumProperty::ValueToText(const void* ValuePtr) const {
    return std::string(*Enum->ValueToString(ReadValue(ValuePtr)));
}

bool FEnumProperty::ValueFromText(void* ValuePtr, const std::string& Text, const FPropertyTextContext&) const {
    int64 Parsed = 0;
    if (!Enum->TryParseValue(LString(Text.c_str()), Parsed) || !IsValueRepresentable(Parsed)) {
        return false;
    }
    WriteValue(ValuePtr, Parsed);
    return true;
}

void FEnumProperty::CopyValuePtr(void* Dest, const void* Src) const {
    std::memcpy(Dest, Src, static_cast<std::size_t>(GetSize()));
}

bool FEnumProperty::ValuesIdentical(const void* A, const void* B) const {
    return std::memcmp(A, B, static_cast<std::size_t>(GetSize())) == 0;
}

void FEnumProperty::InitializeValue(void* ValuePtr) const {
    std::memset(ValuePtr, 0, static_cast<std::size_t>(GetSize()));
}

// ---------------------------------------------------------------------------
// FStructProperty
// ---------------------------------------------------------------------------

FStructProperty::FStructProperty(LName InName, int32 InOffset, const LStruct* InStruct, EPropertyFlags InFlags)
    : FProperty(InName, EPropertyType::Struct, InOffset, InStruct != nullptr ? InStruct->GetStructureSize() : 0,
                InStruct != nullptr ? InStruct->GetMinAlignment() : 1, InFlags),
      Struct(InStruct) {
    check(InStruct != nullptr);
}

std::string FStructProperty::ValueToText(const void* ValuePtr) const {
    return std::string(*Struct->ExportText(ValuePtr));
}

LString FStructProperty::GetBinaryTypeName() const {
    return "Struct:" + Struct->GetNameString();
}

bool FStructProperty::WriteBinary(FBinaryWriter& Writer, const void* Value) const {
    return Writer.WriteStruct(*Struct, Value);
}

bool FStructProperty::ReadBinary(FBinaryReader& Reader, void* Value) const {
    return Reader.ReadStruct(*Struct, Value);
}

bool FStructProperty::ValueFromText(void* ValuePtr, const std::string& Text,
                                    const FPropertyTextContext& Context) const {
    return Struct->ImportText(ValuePtr, LString(Text.c_str()), Context);
}

void FStructProperty::CopyValuePtr(void* Dest, const void* Src) const {
    Struct->CopyStruct(Dest, Src);
}

bool FStructProperty::ValuesIdentical(const void* A, const void* B) const {
    return Struct->CompareStruct(A, B);
}

void FStructProperty::InitializeValue(void* ValuePtr) const {
    Struct->InitializeStruct(ValuePtr);
}

void FStructProperty::DestroyValue(void* ValuePtr) const {
    Struct->DestroyStruct(ValuePtr);
}

// ---------------------------------------------------------------------------
// FObjectProperty
// ---------------------------------------------------------------------------

std::string FObjectProperty::ValueToText(const void* ValuePtr) const {
    const LObject* Object = *static_cast<LObject* const*>(ValuePtr);
    if (Object == nullptr) {
        return std::string("None");
    }
    return std::string(*Object->GetPathName());
}

LString FObjectProperty::GetBinaryTypeName() const {
    const LClass* Class = GetPropertyClass();
    return "Object:" + (Class ? Class->GetNameString() : LString("*"));
}

bool FObjectProperty::WriteBinary(FBinaryWriter& Writer, const void* Value) const {
    const LObject* Object = *static_cast<LObject* const*>(Value);
    uint32 Id = 0;
    if (Object) {
        if (!Writer.GetContext().SaveReference || !Writer.GetContext().SaveReference(Object, Id) || Id == 0) {
            return Writer.Fail("Object reference is outside the saved graph");
        }
        const LClass* Class = GetPropertyClass();
        if (Class && !Object->IsA(Class)) { return Writer.Fail("Incompatible object reference class"); }
    }
    return Writer.Write(Id);
}

bool FObjectProperty::ReadBinary(FBinaryReader& Reader, void* Value) const {
    uint32 Id = 0;
    if (!Reader.Read(Id)) { return false; }
    LObject* Object = nullptr;
    if (Id != 0) {
        if (!Reader.GetContext().LoadReference || !(Object = Reader.GetContext().LoadReference(Id))) {
            return Reader.Fail("Invalid archive object reference ID");
        }
        const LClass* Class = GetPropertyClass();
        if (Class && !Object->IsA(Class)) { return Reader.Fail("Incompatible object reference class"); }
    }
    *static_cast<LObject**>(Value) = Object;
    return true;
}

bool FObjectProperty::ValueFromText(void* ValuePtr, const std::string& Text,
                                    const FPropertyTextContext& Context) const {
    const std::string Trimmed = LSG::ReflectionText::Trim(Text);
    if (Trimmed.empty() || Trimmed == "None") {
        *static_cast<LObject**>(ValuePtr) = nullptr;
        return true;
    }
    if (Context.Registry == nullptr) {
        return false;
    }
    LObject* Found = Context.Registry->FindObject(LString(Trimmed.c_str()));
    if (Found == nullptr) {
        return false;
    }
    *static_cast<LObject**>(ValuePtr) = Found;
    return true;
}

void FObjectProperty::CopyValuePtr(void* Dest, const void* Src) const {
    *static_cast<LObject**>(Dest) = *static_cast<LObject* const*>(Src);
}

bool FObjectProperty::ValuesIdentical(const void* A, const void* B) const {
    return *static_cast<LObject* const*>(A) == *static_cast<LObject* const*>(B);
}

void FObjectProperty::InitializeValue(void* ValuePtr) const {
    *static_cast<LObject**>(ValuePtr) = nullptr;
}
