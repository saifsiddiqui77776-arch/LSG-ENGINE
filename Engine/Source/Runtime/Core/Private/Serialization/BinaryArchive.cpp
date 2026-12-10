#include "Serialization/BinaryArchive.h"

#include <algorithm>
#include <unordered_set>

#include "Reflection/Struct.h"

bool FBinaryWriter::WriteBytes(std::span<const uint8> Bytes) {
    if (!IsOk()) { return false; }
    const uint64 Maximum = std::min<uint64>(Context.Limits.MaxBytes, std::numeric_limits<int32>::max());
    const uint64 Required = static_cast<uint64>(Data.Num()) + Bytes.size();
    if (Required > Maximum) { return Fail("Archive byte limit exceeded"); }
    if (Required > static_cast<uint64>(Data.Max())) {
        const uint64 Capacity = std::min(Maximum, std::max(Required, std::max<uint64>(256, Data.Max() * 2ull)));
        Data.Reserve(static_cast<int32>(Capacity));
    }
    const int32 Start = Data.Num();
    Data.SetNum(static_cast<int32>(Required));
    if (!Bytes.empty()) { std::memcpy(Data.GetData() + Start, Bytes.data(), Bytes.size()); }
    return true;
}

bool FBinaryWriter::Write(const LString& Value) {
    const uint32 Size = static_cast<uint32>(Value.Len());
    if (Size > Context.Limits.MaxStringBytes) { return Fail("Archive string limit exceeded"); }
    return Write(Size) && WriteBytes({reinterpret_cast<const uint8*>(*Value), Size});
}

bool FBinaryWriter::WriteBlock(const FBinaryWriter& Block) {
    return IsOk() && Block.IsOk() && Write(static_cast<uint32>(Block.Data.Num())) &&
           WriteBytes({Block.Data.GetData(), static_cast<std::size_t>(Block.Data.Num())});
}

bool FBinaryReader::ReadBytes(std::size_t Size, std::span<const uint8>& Out) {
    if (!IsOk()) { return false; }
    if (Size > Remaining()) { return Fail("Truncated archive payload"); }
    Out = Data.subspan(Position, Size);
    Position += Size;
    return true;
}

bool FBinaryReader::Read(bool& Value) {
    uint8 Byte = 0;
    if (!Read(Byte)) { return false; }
    if (Byte > 1) { return Fail("Invalid binary boolean"); }
    Value = Byte != 0;
    return true;
}

bool FBinaryReader::Read(LString& Value) {
    uint32 Size = 0;
    if (!Read(Size)) { return false; }
    if (Size > Context.Limits.MaxStringBytes || Size > static_cast<uint32>(std::numeric_limits<int32>::max())) {
        return Fail("Archive string limit exceeded");
    }
    std::span<const uint8> Bytes;
    if (!ReadBytes(Size, Bytes) || !Context.Allocate(static_cast<uint64>(Size) + 1)) { return false; }
    Value = LString(reinterpret_cast<const char*>(Bytes.data()), static_cast<int32>(Size));
    return true;
}

bool FBinaryReader::Read(LName& Value) {
    LString Text;
    if (!Read(Text)) { return false; }
    if (std::memchr(*Text, '\0', static_cast<std::size_t>(Text.Len()))) { return Fail("NUL byte in archive name"); }
    Value = LName(Text);
    return true;
}

bool FBinaryReader::ReadBlock(std::span<const uint8>& Out) {
    uint32 Size = 0;
    return Read(Size) && ReadBytes(Size, Out);
}

bool FBinaryWriter::WriteStruct(const LStruct& Type, const void* Instance) {
    uint32 Count = 0;
    Type.ForEachProperty([&](const FProperty& Property) {
        if (!Property.HasAnyFlags(EPropertyFlags::Transient)) { ++Count; }
    });
    if (Count > Context.Limits.MaxProperties) { return Fail("Archive property limit exceeded"); }
    if (!Write(Count)) { return false; }
    bool bOk = true;
    Type.ForEachProperty([&](const FProperty& Property) {
        if (!bOk || Property.HasAnyFlags(EPropertyFlags::Transient)) { return; }
        FBinaryWriter Value(Context, Depth + 1);
        bOk = Value.IsOk() && Property.WriteBinary(Value, Property.ContainerPtrToValuePtr(Instance)) &&
              Write(Property.GetName()) && Write(Property.GetBinaryTypeName()) && WriteBlock(Value);
    });
    return bOk;
}

bool FBinaryReader::ReadStruct(const LStruct& Type, void* Instance) {
    uint32 Count = 0;
    if (!Read(Count)) { return false; }
    // Every field needs at least three uint32 length prefixes, before any data.
    if (Count > Context.Limits.MaxProperties || Count > Remaining() / 12) {
        return Fail("Invalid archive property count");
    }
    std::unordered_set<int32> Seen;
    for (uint32 Index = 0; Index < Count; ++Index) {
        LName Name;
        LString TypeName;
        std::span<const uint8> Payload;
        if (!Read(Name) || !Read(TypeName) || !ReadBlock(Payload)) { return false; }
        if (Name.IsNone() || !Seen.insert(Name.GetComparisonIndex()).second) {
            return Fail("Duplicate or empty archive property name");
        }
        const FProperty* Property = Type.FindProperty(Name);
        if (!Property || Property->HasAnyFlags(EPropertyFlags::Transient)) { continue; }
        if (TypeName != Property->GetBinaryTypeName()) { return Fail("Incompatible archive property type"); }
        FBinaryReader Value(Context, Payload, Depth + 1);
        if (!Value.IsOk() || !Property->ReadBinary(Value, Property->ContainerPtrToValuePtr(Instance))) { return false; }
        if (!Value.AtEnd()) { return Fail("Trailing bytes in archive property"); }
    }
    return true;
}
