#include "ShaderProgramCache.h"

#include "Files/PlatformFile.h"

namespace {
constexpr uint32 MaxBytes = 16 * 1024 * 1024;
uint32 Checksum(const uint8* Data, size_t Size) {
    uint32 Hash = 2166136261u;
    for (size_t I = 0; I < Size; ++I) Hash = (Hash ^ Data[I]) * 16777619u;
    return Hash;
}
void Append(TArray<uint8>& Bytes, uint32 Value) {
    for (unsigned I = 0; I < 4; ++I) Bytes.Add(static_cast<uint8>(Value >> (I * 8)));
}
}
uint64 FShaderProgramCache::Size() const {
    uint64 Bytes = 0;
    for (const auto& [Key, Binary] : Entries) Bytes += Key.size() + Binary.Data.size() + 12;
    return Bytes;
}
const FShaderProgramBinary* FShaderProgramCache::Find(const std::string& Key) const {
    const auto It = Entries.find(Key);
    return It == Entries.end() ? nullptr : &It->second;
}
void FShaderProgramCache::Put(std::string Key, FShaderProgramBinary Binary) {
    if (Key.size() > 256 * 1024 || Binary.Data.empty() || Binary.Data.size() > 4 * 1024 * 1024) return;
    if (Entries.size() >= 64 || Size() + Key.size() + Binary.Data.size() + 12 > MaxBytes - 16) Entries.clear();
    Entries[std::move(Key)] = std::move(Binary);
}
bool FShaderProgramCache::Save(const LString& Path) const {
    if (Path.IsEmpty() || Entries.empty()) return false;
    TArray<uint8> Bytes;
    Append(Bytes, 0x4353474c); Append(Bytes, 1); Append(Bytes, static_cast<uint32>(Entries.size()));
    for (const auto& [Key, Binary] : Entries) {
        Append(Bytes, static_cast<uint32>(Key.size()));
        Append(Bytes, Binary.Format); Append(Bytes, static_cast<uint32>(Binary.Data.size()));
        for (unsigned char Byte : Key) Bytes.Add(Byte);
        for (uint8 Byte : Binary.Data) Bytes.Add(Byte);
    }
    Append(Bytes, Checksum(Bytes.GetData(), static_cast<size_t>(Bytes.Num())));
    return FPlatformFile::WriteFile(Path, Bytes);
}
bool FShaderProgramCache::Load(const LString& Path) {
    Entries.clear();
    const auto SizeOnDisk = FPlatformFile::FileSize(Path);
    if (SizeOnDisk < 16 || SizeOnDisk > MaxBytes) return false;
    TArray<uint8> Bytes;
    if (!FPlatformFile::ReadFile(Path, Bytes)) return false;
    size_t Offset = 0;
    const size_t End = static_cast<size_t>(Bytes.Num()) - 4;
    auto Read = [&]() -> uint32 {
        if (Offset + 4 > static_cast<size_t>(Bytes.Num())) return 0;
        uint32 Value = 0;
        for (unsigned I = 0; I < 4; ++I) Value |= uint32(Bytes[static_cast<int32>(Offset++)]) << (8 * I);
        return Value;
    };
    if (Read() != 0x4353474c || Read() != 1) return false;
    const auto Count = Read();
    if (Count > 64) return false;
    std::map<std::string, FShaderProgramBinary> Candidate;
    for (uint32 I = 0; I < Count; ++I) {
        if (Offset + 12 > End) return false;
        const auto KeySize = Read(); const auto Format = Read(); const auto DataSize = Read();
        if (!KeySize || KeySize > 256 * 1024 || !DataSize || DataSize > 4 * 1024 * 1024 ||
            Offset + KeySize + DataSize > End) return false;
        std::string Key(reinterpret_cast<const char*>(Bytes.GetData() + Offset), KeySize);
        Offset += KeySize;
        FShaderProgramBinary Binary{Format, {Bytes.GetData() + Offset, Bytes.GetData() + Offset + DataSize}};
        Offset += DataSize;
        if (!Candidate.emplace(std::move(Key), std::move(Binary)).second) return false;
    }
    if (Offset != End) return false;
    if (Read() != Checksum(Bytes.GetData(), End)) return false;
    Entries = std::move(Candidate);
    return true;
}
