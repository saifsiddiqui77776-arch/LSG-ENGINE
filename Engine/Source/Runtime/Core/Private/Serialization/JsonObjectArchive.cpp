#include "Serialization/JsonObjectArchive.h"

#include <charconv>
#include <cmath>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "Files/PlatformFile.h"
#include "Reflection/Reflection.h"

namespace {
enum class EJsonKind { Object, Array, String, Number, Bool };
struct FJsonValue {
    EJsonKind Kind = EJsonKind::Object;
    std::string Text;
    std::vector<std::string> Keys;
    std::vector<FJsonValue> Values;
};

bool IsUtf8(std::string_view Text) {
    for (std::size_t I = 0; I < Text.size();) {
        const auto C = static_cast<uint8>(Text[I++]);
        if (C < 0x80) { continue; }
        uint32 Code = 0, Count = 0, Minimum = 0;
        if (C >= 0xc2 && C <= 0xdf) { Code = C & 31; Count = 1; Minimum = 0x80; }
        else if (C >= 0xe0 && C <= 0xef) { Code = C & 15; Count = 2; Minimum = 0x800; }
        else if (C >= 0xf0 && C <= 0xf4) { Code = C & 7; Count = 3; Minimum = 0x10000; }
        else { return false; }
        if (Count > Text.size() - I) { return false; }
        for (uint32 J = 0; J < Count; ++J) {
            const auto Next = static_cast<uint8>(Text[I++]);
            if ((Next & 0xc0) != 0x80) { return false; }
            Code = (Code << 6) | (Next & 63);
        }
        if (Code < Minimum || Code > 0x10ffff || (Code >= 0xd800 && Code <= 0xdfff)) { return false; }
    }
    return true;
}

// Parse numbers as tokens, never through double: uint64 and int64 must remain exact.
class FJsonParser {
public:
    FJsonParser(std::string_view In, FBinaryArchiveContext& InContext) : Input(In), Context(InContext) {}
    bool Parse(FJsonValue& Out) {
        if (Input.size() > Context.Limits.MaxBytes) { return Context.Fail("JSON byte limit exceeded"); }
        if (!Value(Out, 0)) { return false; }
        Space();
        return Position == Input.size() || Context.Fail("Trailing JSON input");
    }
private:
    void Space() {
        while (Position < Input.size() && (Input[Position] == ' ' || Input[Position] == '\n' ||
               Input[Position] == '\r' || Input[Position] == '\t')) { ++Position; }
    }
    bool Take(char C) {
        Space();
        if (Position < Input.size() && Input[Position] == C) { ++Position; return true; }
        return false;
    }
    bool Hex(uint32& Code) {
        Code = 0;
        for (int I = 0; I < 4; ++I) {
            if (Position == Input.size()) { return false; }
            const char C = Input[Position++];
            const int Digit = C >= '0' && C <= '9' ? C - '0' :
                              C >= 'a' && C <= 'f' ? C - 'a' + 10 :
                              C >= 'A' && C <= 'F' ? C - 'A' + 10 : -1;
            if (Digit < 0) { return false; }
            Code = (Code << 4) | static_cast<uint32>(Digit);
        }
        return true;
    }
    bool String(std::string& Out) {
        if (!Take('"')) { return Context.Fail("Expected JSON string"); }
        while (Position < Input.size()) {
            const auto C = static_cast<uint8>(Input[Position++]);
            if (C == '"') { return IsUtf8(Out) || Context.Fail("Invalid UTF-8 in JSON string"); }
            if (C < 32) { return Context.Fail("Unescaped JSON control character"); }
            if (!Context.Allocate(4)) { return false; }
            if (C != '\\') { Out.push_back(static_cast<char>(C)); }
            else {
                if (Position == Input.size()) { break; }
                const char Escape = Input[Position++];
                switch (Escape) {
                    case '"': case '\\': case '/': Out.push_back(Escape); break;
                    case 'b': Out.push_back('\b'); break;
                    case 'f': Out.push_back('\f'); break;
                    case 'n': Out.push_back('\n'); break;
                    case 'r': Out.push_back('\r'); break;
                    case 't': Out.push_back('\t'); break;
                    case 'u': {
                        uint32 Code = 0;
                        if (!Hex(Code)) { return Context.Fail("Invalid JSON Unicode escape"); }
                        if (Code >= 0xd800 && Code <= 0xdbff) {
                            uint32 Low = 0;
                            if (Position + 2 > Input.size() || Input.substr(Position, 2) != "\\u") {
                                return Context.Fail("Missing JSON low surrogate");
                            }
                            Position += 2;
                            if (!Hex(Low) || Low < 0xdc00 || Low > 0xdfff) { return Context.Fail("Invalid JSON low surrogate"); }
                            Code = 0x10000 + ((Code - 0xd800) << 10) + Low - 0xdc00;
                        } else if (Code >= 0xdc00 && Code <= 0xdfff) { return Context.Fail("Unpaired JSON surrogate"); }
                        if (Code < 0x80) { Out.push_back(static_cast<char>(Code)); }
                        else {
                            if (Code >= 0x10000) { Out.push_back(static_cast<char>(0xf0 | (Code >> 18))); }
                            if (Code >= 0x800) { Out.push_back(static_cast<char>((Code >= 0x10000 ? 0x80 : 0xe0) | ((Code >> 12) & 63))); }
                            Out.push_back(static_cast<char>((Code >= 0x800 ? 0x80 : 0xc0) | ((Code >> 6) & 63)));
                            Out.push_back(static_cast<char>(0x80 | (Code & 63)));
                        }
                        break;
                    }
                    default: return Context.Fail("Invalid JSON escape");
                }
            }
            if (Out.size() > Context.Limits.MaxStringBytes) { return Context.Fail("JSON string limit exceeded"); }
        }
        return Context.Fail("Unterminated JSON string");
    }
    bool Value(FJsonValue& Out, uint64 Depth) {
        // JSON envelopes add levels around each reflected value; reflection depth is checked again by the bridge.
        if (Depth > static_cast<uint64>(Context.Limits.MaxDepth) * 4 + 8 ||
            !Context.Allocate(sizeof(FJsonValue) * 2)) { return Context.Fail("JSON nesting/allocation limit exceeded"); }
        Space();
        if (Position == Input.size()) { return Context.Fail("Missing JSON value"); }
        const char C = Input[Position];
        if (C == '"') { Out.Kind = EJsonKind::String; return String(Out.Text); }
        if (C == '{' || C == '[') {
            ++Position;
            Out.Kind = C == '{' ? EJsonKind::Object : EJsonKind::Array;
            const char End = C == '{' ? '}' : ']';
            if (Take(End)) { return true; }
            std::unordered_set<std::string> Seen;
            do {
                if (C == '{') {
                    std::string Key;
                    if (!String(Key)) { return false; }
                    if (!Seen.insert(Key).second || !Take(':')) { return Context.Fail("Duplicate JSON key or missing colon"); }
                    Out.Keys.push_back(std::move(Key));
                }
                if (Out.Values.size() >= Context.Limits.MaxArrayElements) { return Context.Fail("JSON collection limit exceeded"); }
                if (!Value(Out.Values.emplace_back(), Depth + 1)) { return false; }
                if (Take(End)) { return true; }
            } while (Take(','));
            return Context.Fail("Missing JSON comma or closing delimiter");
        }
        for (const std::string_view Literal : {std::string_view("true"), std::string_view("false")}) {
            if (Input.substr(Position, Literal.size()) == Literal) {
                Position += Literal.size(); Out.Kind = EJsonKind::Bool; Out.Text = Literal; return true;
            }
        }
        const std::size_t Start = Position;
        if (Input[Position] == '-') { ++Position; }
        if (Position == Input.size()) { return Context.Fail("Invalid JSON number"); }
        if (Input[Position] == '0') { ++Position; }
        else {
            if (Input[Position] < '1' || Input[Position] > '9') { return Context.Fail("Invalid JSON value"); }
            while (Position < Input.size() && Input[Position] >= '0' && Input[Position] <= '9') { ++Position; }
        }
        if (Position < Input.size() && Input[Position] == '.') {
            const std::size_t Begin = ++Position;
            while (Position < Input.size() && Input[Position] >= '0' && Input[Position] <= '9') { ++Position; }
            if (Begin == Position) { return Context.Fail("Invalid JSON fraction"); }
        }
        if (Position < Input.size() && (Input[Position] == 'e' || Input[Position] == 'E')) {
            ++Position;
            if (Position < Input.size() && (Input[Position] == '+' || Input[Position] == '-')) { ++Position; }
            const std::size_t Begin = Position;
            while (Position < Input.size() && Input[Position] >= '0' && Input[Position] <= '9') { ++Position; }
            if (Begin == Position) { return Context.Fail("Invalid JSON exponent"); }
        }
        if (Position - Start > Context.Limits.MaxStringBytes || !Context.Allocate(Position - Start)) {
            return Context.Fail("JSON number limit exceeded");
        }
        Out.Kind = EJsonKind::Number; Out.Text = Input.substr(Start, Position - Start); return true;
    }
    std::string_view Input;
    FBinaryArchiveContext& Context;
    std::size_t Position = 0;
};

const FJsonValue* Member(const FJsonValue& Object, std::string_view Key) {
    if (Object.Kind != EJsonKind::Object) { return nullptr; }
    for (std::size_t I = 0; I < Object.Keys.size(); ++I) { if (Object.Keys[I] == Key) { return &Object.Values[I]; } }
    return nullptr;
}

// Bounded writer also validates UTF-8 on export; LString itself permits arbitrary bytes.
class FJsonWriter {
public:
    explicit FJsonWriter(FBinaryArchiveContext& InContext) : Context(InContext) {}
    bool Add(std::string_view Text) {
        if (!Context.Error.IsEmpty()) { return false; }
        if (Text.size() > Context.Limits.MaxBytes || Data.size() > Context.Limits.MaxBytes - Text.size() ||
            Data.size() + Text.size() > static_cast<std::size_t>(std::numeric_limits<int32>::max())) {
            return Context.Fail("JSON byte limit exceeded");
        }
        Data += Text; return true;
    }
    bool Quote(std::string_view Text) {
        if (Text.size() > Context.Limits.MaxStringBytes || !IsUtf8(Text)) { return Context.Fail("Invalid UTF-8 or oversized JSON string"); }
        if (!Add("\"")) { return false; }
        for (const unsigned char C : Text) {
            if (C == '"' || C == '\\') { const char Escape[] = {'\\', static_cast<char>(C)}; if (!Add({Escape, 2})) { return false; } }
            else if (C < 32) {
                constexpr char Hex[] = "0123456789abcdef";
                const char Escape[] = {'\\', 'u', '0', '0', Hex[C >> 4], Hex[C & 15]};
                if (!Add({Escape, 6})) { return false; }
            } else { const char Byte = static_cast<char>(C); if (!Add({&Byte, 1})) { return false; } }
        }
        return Add("\"");
    }
    LString Take() const { return LString(Data.data(), static_cast<int32>(Data.size())); }
private:
    FBinaryArchiveContext& Context;
    std::string Data;
};

bool ExportValue(FBinaryReader& Reader, std::string_view Type, FJsonWriter& Json);
bool ExportFields(FBinaryReader& Reader, FJsonWriter& Json) {
    uint32 Count = 0;
    if (!Reader.Read(Count) || Count > Reader.GetContext().Limits.MaxProperties || !Json.Add("[")) { return false; }
    for (uint32 I = 0; I < Count; ++I) {
        LString Name, Type;
        std::span<const uint8> Payload;
        if (!Reader.Read(Name) || !Reader.Read(Type) || !Reader.ReadBlock(Payload)) { return false; }
        FBinaryReader Value(Reader.GetContext(), Payload, Reader.GetDepth() + 1);
        if ((I && !Json.Add(",")) || !Json.Add("\n{\"name\":") || !Json.Quote({*Name, static_cast<std::size_t>(Name.Len())}) ||
            !Json.Add(",\"type\":") || !Json.Quote(*Type) || !Json.Add(",\"value\":") ||
            !Value.IsOk() || !ExportValue(Value, *Type, Json) || !Value.AtEnd() || !Json.Add("}")) { return false; }
    }
    return Json.Add("]");
}

template <typename T> bool ExportNumber(FBinaryReader& Reader, FJsonWriter& Json) {
    T Value{};
    if (!Reader.Read(Value)) { return false; }
    char Buffer[128];
    if constexpr (std::is_floating_point_v<T>) {
        if (!std::isfinite(Value)) {
            using U = std::conditional_t<sizeof(T) == 4, uint32, uint64>;
            const auto Result = std::to_chars(Buffer, Buffer + sizeof(Buffer), std::bit_cast<U>(Value), 16);
            return Json.Quote(std::string("bits:") + std::string(Buffer, Result.ptr));
        }
    }
    const auto Result = std::to_chars(Buffer, Buffer + sizeof(Buffer), Value);
    return Result.ec == std::errc{} && Json.Add({Buffer, static_cast<std::size_t>(Result.ptr - Buffer)});
}

bool ExportValue(FBinaryReader& Reader, std::string_view Type, FJsonWriter& Json) {
    if (Type == "Bool") { bool Value = false; return Reader.Read(Value) && Json.Add(Value ? "true" : "false"); }
    if (Type == "String" || Type == "Name") {
        LString Value;
        return Reader.Read(Value) && Json.Quote({*Value, static_cast<std::size_t>(Value.Len())});
    }
    if (Type.starts_with("Struct:")) { return ExportFields(Reader, Json); }
    if (Type.starts_with("Array<") && Type.ends_with(">")) {
        uint32 Count = 0;
        if (!Reader.Read(Count) || Count > Reader.GetContext().Limits.MaxArrayElements || !Json.Add("[")) { return false; }
        for (uint32 I = 0; I < Count; ++I) {
            std::span<const uint8> Payload;
            if (!Reader.ReadBlock(Payload)) { return false; }
            FBinaryReader Item(Reader.GetContext(), Payload, Reader.GetDepth() + 1);
            if ((I && !Json.Add(",")) || !Item.IsOk() || !ExportValue(Item, Type.substr(6, Type.size() - 7), Json) || !Item.AtEnd()) { return false; }
        }
        return Json.Add("]");
    }
    int Count = Type == "Vector2D" ? 2 : (Type == "Vector" || Type == "Rotator") ? 3 :
                (Type == "Quat" || Type == "Color" || Type == "LinearColor") ? 4 : 0;
    if (Count) {
        if (!Json.Add("[")) { return false; }
        for (int I = 0; I < Count; ++I) {
            if ((I && !Json.Add(",")) || !(Type == "Color" ? ExportNumber<uint8>(Reader, Json) : ExportNumber<float>(Reader, Json))) { return false; }
        }
        return Json.Add("]");
    }
    if (Type.starts_with("Object:")) { return ExportNumber<uint32>(Reader, Json); }
    if (Type.starts_with("Enum:")) { return ExportNumber<int64>(Reader, Json); }
    if (Type == "Int8") { return ExportNumber<int8>(Reader, Json); }
    if (Type == "Int16") { return ExportNumber<int16>(Reader, Json); }
    if (Type == "Int32") { return ExportNumber<int32>(Reader, Json); }
    if (Type == "Int64") { return ExportNumber<int64>(Reader, Json); }
    if (Type == "UInt8") { return ExportNumber<uint8>(Reader, Json); }
    if (Type == "UInt16") { return ExportNumber<uint16>(Reader, Json); }
    if (Type == "UInt32") { return ExportNumber<uint32>(Reader, Json); }
    if (Type == "UInt64") { return ExportNumber<uint64>(Reader, Json); }
    if (Type == "Float") { return ExportNumber<float>(Reader, Json); }
    if (Type == "Double") { return ExportNumber<double>(Reader, Json); }
    return Reader.Fail("Unsupported JSON property type");
}

template <typename T> bool ImportNumber(const FJsonValue& Json, FBinaryWriter& Writer) {
    T Value{};
    if constexpr (std::is_floating_point_v<T>) {
        if (Json.Kind == EJsonKind::String && Json.Text.starts_with("bits:")) {
            using U = std::conditional_t<sizeof(T) == 4, uint32, uint64>;
            U Bits = 0;
            const auto Result = std::from_chars(Json.Text.data() + 5, Json.Text.data() + Json.Text.size(), Bits, 16);
            if (Result.ec != std::errc{} || Result.ptr != Json.Text.data() + Json.Text.size()) { return Writer.Fail("Invalid JSON float bits"); }
            Value = std::bit_cast<T>(Bits);
            if (std::isfinite(Value)) { return Writer.Fail("Float bit strings are reserved for nonfinite values"); }
            return Writer.Write(Value);
        }
    }
    if (Json.Kind != EJsonKind::Number) { return Writer.Fail("Expected JSON number"); }
    const auto Result = std::from_chars(Json.Text.data(), Json.Text.data() + Json.Text.size(), Value);
    if (Result.ec != std::errc{} || Result.ptr != Json.Text.data() + Json.Text.size()) { return Writer.Fail("Invalid or out-of-range JSON number"); }
    if constexpr (std::is_floating_point_v<T>) {
        if (!std::isfinite(Value)) { return Writer.Fail("Nonfinite JSON number"); }
    }
    return Writer.Write(Value);
}

bool ImportValue(const FJsonValue& Json, std::string_view Type, FBinaryWriter& Writer);
bool ImportFields(const FJsonValue& Json, FBinaryWriter& Writer) {
    if (Json.Kind != EJsonKind::Array || Json.Values.size() > Writer.GetContext().Limits.MaxProperties) { return Writer.Fail("Invalid JSON fields"); }
    if (!Writer.Write(static_cast<uint32>(Json.Values.size()))) { return false; }
    for (const FJsonValue& Field : Json.Values) {
        const auto* Name = Member(Field, "name");
        const auto* Type = Member(Field, "type");
        const auto* Value = Member(Field, "value");
        if (!Name || !Type || !Value || Name->Kind != EJsonKind::String || Type->Kind != EJsonKind::String ||
            Name->Text.find('\0') != std::string::npos) { return Writer.Fail("Invalid JSON field record"); }
        FBinaryWriter Payload(Writer.GetContext(), Writer.GetDepth() + 1);
        if (!Payload.IsOk() || !ImportValue(*Value, Type->Text, Payload) ||
            !Writer.Write(LString(Name->Text.data(), static_cast<int32>(Name->Text.size()))) ||
            !Writer.Write(LString(Type->Text.data(), static_cast<int32>(Type->Text.size()))) || !Writer.WriteBlock(Payload)) { return false; }
    }
    return true;
}

bool ImportValue(const FJsonValue& Json, std::string_view Type, FBinaryWriter& Writer) {
    if (Type == "Bool") { return (Json.Kind == EJsonKind::Bool && Writer.Write(Json.Text == "true")) || Writer.Fail("Expected JSON boolean"); }
    if (Type == "String" || Type == "Name") {
        if (Json.Kind != EJsonKind::String || (Type == "Name" && Json.Text.find('\0') != std::string::npos)) { return Writer.Fail("Invalid JSON string/name"); }
        return Writer.Write(LString(Json.Text.data(), static_cast<int32>(Json.Text.size())));
    }
    if (Type.starts_with("Struct:")) { return ImportFields(Json, Writer); }
    if (Type.starts_with("Array<") && Type.ends_with(">")) {
        if (Json.Kind != EJsonKind::Array || Json.Values.size() > Writer.GetContext().Limits.MaxArrayElements) { return Writer.Fail("Invalid JSON array"); }
        if (!Writer.Write(static_cast<uint32>(Json.Values.size()))) { return false; }
        for (const FJsonValue& Item : Json.Values) {
            FBinaryWriter Payload(Writer.GetContext(), Writer.GetDepth() + 1);
            if (!Payload.IsOk() || !ImportValue(Item, Type.substr(6, Type.size() - 7), Payload) || !Writer.WriteBlock(Payload)) { return false; }
        }
        return true;
    }
    const std::size_t Count = Type == "Vector2D" ? 2 : (Type == "Vector" || Type == "Rotator") ? 3 :
                              (Type == "Quat" || Type == "Color" || Type == "LinearColor") ? 4 : 0;
    if (Count) {
        if (Json.Kind != EJsonKind::Array || Json.Values.size() != Count) { return Writer.Fail("Invalid JSON math components"); }
        for (const FJsonValue& Item : Json.Values) {
            if (!(Type == "Color" ? ImportNumber<uint8>(Item, Writer) : ImportNumber<float>(Item, Writer))) { return false; }
        }
        return true;
    }
    if (Type.starts_with("Object:")) { return ImportNumber<uint32>(Json, Writer); }
    if (Type.starts_with("Enum:")) { return ImportNumber<int64>(Json, Writer); }
    if (Type == "Int8") { return ImportNumber<int8>(Json, Writer); }
    if (Type == "Int16") { return ImportNumber<int16>(Json, Writer); }
    if (Type == "Int32") { return ImportNumber<int32>(Json, Writer); }
    if (Type == "Int64") { return ImportNumber<int64>(Json, Writer); }
    if (Type == "UInt8") { return ImportNumber<uint8>(Json, Writer); }
    if (Type == "UInt16") { return ImportNumber<uint16>(Json, Writer); }
    if (Type == "UInt32") { return ImportNumber<uint32>(Json, Writer); }
    if (Type == "UInt64") { return ImportNumber<uint64>(Json, Writer); }
    if (Type == "Float") { return ImportNumber<float>(Json, Writer); }
    if (Type == "Double") { return ImportNumber<double>(Json, Writer); }
    return Writer.Fail("Unsupported JSON property type");
}

bool ExportGraph(const TArray<uint8>& Data, FBinaryArchiveContext& Context, FJsonWriter& Json) {
    FBinaryReader Reader(Context, {Data.GetData(), static_cast<std::size_t>(Data.Num())});
    uint32 Magic = 0, Version = 0, Features = 0, Count = 0;
    if (!Reader.Read(Magic) || !Reader.Read(Version) || !Reader.Read(Features) || !Reader.Read(Count) ||
        !Json.Add("{\"format\":\"LSGJ\",\"version\":1,\"objects\":[")) { return false; }
    for (uint32 I = 0; I < Count; ++I) {
        LString Class, Name;
        if ((I && !Json.Add(",")) || !Reader.Read(Class) || !Reader.Read(Name) ||
            !Json.Add("\n{\"class\":") || !Json.Quote(*Class) || !Json.Add(",\"name\":") || !Json.Quote(*Name) || !Json.Add(",\"guid\":[")) { return false; }
        for (int J = 0; J < 4; ++J) {
            if ((J && !Json.Add(",")) || !ExportNumber<uint32>(Reader, Json)) { return false; }
        }
        std::span<const uint8> Payload;
        if (!Json.Add("],\"flags\":") || !ExportNumber<uint32>(Reader, Json) || !Json.Add(",\"outer\":") ||
            !ExportNumber<uint32>(Reader, Json) || !Reader.ReadBlock(Payload) || !Json.Add(",\"properties\":")) { return false; }
        FBinaryReader Fields(Context, Payload, 1);
        if (!Fields.IsOk() || !ExportFields(Fields, Json) || !Fields.AtEnd() || !Json.Add("}")) { return false; }
    }
    return Reader.AtEnd() && Json.Add("]}\n");
}

bool ImportGraph(const FJsonValue& Json, FBinaryWriter& Writer) {
    const auto* Format = Member(Json, "format");
    const auto* Version = Member(Json, "version");
    const auto* Objects = Member(Json, "objects");
    if (!Format || Format->Kind != EJsonKind::String || Format->Text != "LSGJ" || !Version ||
        Version->Kind != EJsonKind::Number || Version->Text != "1" || !Objects || Objects->Kind != EJsonKind::Array ||
        Objects->Values.size() > Writer.GetContext().Limits.MaxObjects) { return Writer.Fail("Invalid JSON archive header/version/object count"); }
    if (!Writer.Write(FBinaryObjectArchive::Magic) || !Writer.Write(FBinaryObjectArchive::Version) ||
        !Writer.Write(uint32{0}) || !Writer.Write(static_cast<uint32>(Objects->Values.size()))) { return false; }
    for (const FJsonValue& Object : Objects->Values) {
        const auto* Class = Member(Object, "class");
        const auto* Name = Member(Object, "name");
        const auto* Guid = Member(Object, "guid");
        const auto* Flags = Member(Object, "flags");
        const auto* Outer = Member(Object, "outer");
        const auto* Properties = Member(Object, "properties");
        if (!Class || !Name || !Guid || !Flags || !Outer || !Properties || Guid->Kind != EJsonKind::Array || Guid->Values.size() != 4) {
            return Writer.Fail("Invalid JSON object record");
        }
        if (!ImportValue(*Class, "Name", Writer) || !ImportValue(*Name, "Name", Writer)) { return false; }
        for (const FJsonValue& Part : Guid->Values) { if (!ImportNumber<uint32>(Part, Writer)) { return false; } }
        FBinaryWriter Payload(Writer.GetContext(), 1);
        if (!ImportNumber<uint32>(*Flags, Writer) || !ImportNumber<uint32>(*Outer, Writer) || !Payload.IsOk() ||
            !ImportFields(*Properties, Payload) || !Writer.WriteBlock(Payload)) { return false; }
    }
    return true;
}
}  // namespace

bool FJsonObjectArchive::Save(const FObjectRegistry& Registry, LString& OutJson, LString& OutError, const FArchiveLimits& Limits) {
    TArray<uint8> Data;
    if (!FBinaryObjectArchive::Save(Registry, Data, OutError, Limits)) { return false; }
    FBinaryArchiveContext Context(Limits);
    FJsonWriter Json(Context);
    const bool bSaved = ExportGraph(Data, Context, Json);
    if (!bSaved && Context.Error.IsEmpty()) { Context.Fail("Could not export JSON archive"); }
    OutError = Context.Error;
    if (bSaved) { OutJson = Json.Take(); }
    return bSaved;
}

bool FJsonObjectArchive::Load(const LString& Json, FObjectRegistry& Registry, LString& OutError, const FArchiveLimits& Limits) {
    (void)LPackage::StaticClass();
    return Load(Json, Registry, FReflectionRegistry::Get(), OutError, Limits);
}

bool FJsonObjectArchive::Load(const LString& Json, FObjectRegistry& Registry, FReflectionRegistry& Types,
                              LString& OutError, const FArchiveLimits& Limits) {
    FBinaryArchiveContext Context(Limits);
    FJsonValue Root;
    FJsonParser Parser({*Json, static_cast<std::size_t>(Json.Len())}, Context);
    FBinaryWriter Writer(Context);
    if (!Parser.Parse(Root) || !ImportGraph(Root, Writer)) { OutError = Context.Error; return false; }
    const auto Data = Writer.TakeData();
    return FBinaryObjectArchive::Load({Data.GetData(), static_cast<std::size_t>(Data.Num())}, Registry, Types, OutError, Limits);
}

bool FJsonObjectArchive::SaveFile(const LString& Path, const FObjectRegistry& Registry, LString& OutError, const FArchiveLimits& Limits) {
    LString Json;
    if (!Save(Registry, Json, OutError, Limits)) { return false; }
    if (!FPlatformFile::WriteStringToFile(Path, Json)) { OutError = "Could not write JSON object archive"; return false; }
    return true;
}

bool FJsonObjectArchive::LoadFile(const LString& Path, FObjectRegistry& Registry, LString& OutError, const FArchiveLimits& Limits) {
    const int64 Size = FPlatformFile::FileSize(Path);
    if (Size < 0 || static_cast<uint64>(Size) > Limits.MaxBytes) { OutError = "JSON archive missing or exceeds byte limit"; return false; }
    LString Json;
    if (!FPlatformFile::ReadFileToString(Path, Json)) { OutError = "Could not read JSON object archive"; return false; }
    return Load(Json, Registry, OutError, Limits);
}
