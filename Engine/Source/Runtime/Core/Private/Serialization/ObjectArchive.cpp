#include "Serialization/ObjectArchive.h"

#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "Files/PlatformFile.h"
#include "Objects/Object.h"
#include "Reflection/Reflection.h"

namespace {
constexpr EObjectFlags OmittedFlags = EObjectFlags::Transient | EObjectFlags::PendingKill | EObjectFlags::ClassDefaultObject;
constexpr EObjectFlags StoredFlags = EObjectFlags::Public | EObjectFlags::Standalone | EObjectFlags::Transactional;

bool IsValidObjectName(LName Name) {
    return !Name.IsNone() && !Name.ToString().Contains(".");
}

struct FLoadRecord {
    LObject* Object;
    const LClass* Class;
    std::span<const uint8> Payload;
    uint32 OuterDepth;
};
}  // namespace

bool FBinaryObjectArchive::Save(const FObjectRegistry& Registry, TArray<uint8>& OutData, LString& OutError,
                               const FArchiveLimits& Limits) {
    FBinaryArchiveContext Context(Limits);
    const bool bSaved = [&]() {
        std::lock_guard<std::mutex> Lock(Registry.Mutex);
        std::vector<const LObject*> Objects;
        std::vector<uint32> OuterDepths;
        std::unordered_map<const LObject*, uint32> Ids;
        std::unordered_set<const LObject*> Omitted;
        std::set<FGuid> Guids;
        // Reverse the descending path index: local outers always precede their descendants.
        for (auto It = Registry.Objects.rbegin(); It != Registry.Objects.rend(); ++It) {
            const LObject* Object = It->second.get();
            if (Object->HasAnyFlags(OmittedFlags) || Omitted.contains(Object->GetOuter())) {
                Omitted.insert(Object);
                continue;
            }
            if (!IsValidObjectName(Object->GetName())) { return Context.Fail("Invalid archive object name"); }
            if (Object->GetOuter() && !Ids.contains(Object->GetOuter())) {
                return Context.Fail("Object outer is outside the saved graph");
            }
            const uint32 OuterDepth = Object->GetOuter() ? OuterDepths[Ids.find(Object->GetOuter())->second - 1] + 1 : 0;
            if (OuterDepth > Limits.MaxDepth) { return Context.Fail("Archive outer nesting limit exceeded"); }
            if (It->first.size() > Limits.MaxStringBytes) { return Context.Fail("Archive object path limit exceeded"); }
            if (!Object->GetObjectGuid().IsValid() || !Guids.insert(Object->GetObjectGuid()).second) {
                return Context.Fail("Invalid or duplicate object GUID");
            }
            if (Objects.size() >= Limits.MaxObjects || Objects.size() >= std::numeric_limits<uint32>::max()) {
                return Context.Fail("Archive object limit exceeded");
            }
            Objects.push_back(Object);
            OuterDepths.push_back(OuterDepth);
            Ids.emplace(Object, static_cast<uint32>(Objects.size()));
        }
        Context.SaveReference = [&](const LObject* Object, uint32& OutId) {
            const auto It = Ids.find(Object);
            if (It == Ids.end()) { return false; }
            OutId = It->second;
            return true;
        };
        FBinaryWriter Writer(Context);
        if (!Writer.Write(Magic) || !Writer.Write(Version) || !Writer.Write(uint32{0}) ||
            !Writer.Write(static_cast<uint32>(Objects.size()))) { return false; }
        for (const LObject* Object : Objects) {
            const LClass* Class = Object->GetClass();
            if (!Class || Class->IsAbstract()) { return Context.Fail("Object class cannot be loaded"); }
            const uint32 OuterId = Object->GetOuter() ? Ids.find(Object->GetOuter())->second : 0;
            FBinaryWriter Properties(Context, 1);
            if (!Properties.IsOk() || !Properties.WriteStruct(*Class, Object) ||
                !Writer.Write(Class->GetName()) || !Writer.Write(Object->GetName()) ||
                !Writer.Write(Object->GetObjectGuid()) ||
                !Writer.Write(static_cast<uint32>(Object->GetFlags() & StoredFlags)) ||
                !Writer.Write(OuterId) || !Writer.WriteBlock(Properties)) { return false; }
        }
        OutData = Writer.TakeData();
        return true;
    }();
    OutError = Context.Error;
    return bSaved;
}

bool FBinaryObjectArchive::Load(std::span<const uint8> Data, FObjectRegistry& Registry, LString& OutError,
                               const FArchiveLimits& Limits) {
    (void)LPackage::StaticClass();
    return Load(Data, Registry, FReflectionRegistry::Get(), OutError, Limits);
}

bool FBinaryObjectArchive::Load(std::span<const uint8> Data, FObjectRegistry& Registry, FReflectionRegistry& Types,
                               LString& OutError, const FArchiveLimits& Limits) {
    FBinaryArchiveContext Context(Limits);
    const bool bLoaded = [&]() {
        FBinaryReader Reader(Context, Data);
        uint32 FileMagic = 0, FileVersion = 0, Features = 0, Count = 0;
        if (!Reader.Read(FileMagic) || !Reader.Read(FileVersion) || !Reader.Read(Features) || !Reader.Read(Count)) {
            return false;
        }
        if (FileMagic != Magic) { return Context.Fail("Invalid binary object archive magic"); }
        if (FileVersion != Version || Features != 0) { return Context.Fail("Unsupported binary object archive version/features"); }
        if (Count > Limits.MaxObjects || Count > Reader.Remaining() / 40) { return Context.Fail("Invalid archive object count"); }
        if (!Context.Allocate(static_cast<uint64>(Count) * sizeof(FLoadRecord))) { return false; }
        FObjectRegistry Staged;
        std::vector<FLoadRecord> Records;
        Records.reserve(Count);
        std::set<FGuid> Guids;
        for (uint32 Index = 0; Index < Count; ++Index) {
            LName ClassName, Name;
            FGuid Guid;
            uint32 Flags = 0, OuterId = 0;
            std::span<const uint8> Payload;
            if (!Reader.Read(ClassName) || !Reader.Read(Name) || !Reader.Read(Guid) || !Reader.Read(Flags) ||
                !Reader.Read(OuterId) || !Reader.ReadBlock(Payload)) { return false; }
            if (!IsValidObjectName(Name) || !Guid.IsValid() || !Guids.insert(Guid).second || OuterId > Index ||
                (Flags & ~static_cast<uint32>(StoredFlags)) != 0) { return Context.Fail("Invalid archive object identity/outer/flags"); }
            const LClass* Class = Types.FindClass(ClassName);
            if (!Class || Class->IsAbstract()) { return Context.Fail("Unknown or abstract archive class"); }
            if (!Context.Allocate(static_cast<uint64>(Class->GetStructureSize()))) { return false; }
            LObject* Outer = OuterId == 0 ? nullptr : Records[OuterId - 1].Object;
            const uint32 OuterDepth = OuterId == 0 ? 0 : Records[OuterId - 1].OuterDepth + 1;
            if (OuterDepth > Limits.MaxDepth) { return Context.Fail("Archive outer nesting limit exceeded"); }
            const LString Path = Outer ? Outer->GetPathName() + "." + Name.ToString() : Name.ToString();
            if (static_cast<uint32>(Path.Len()) > Limits.MaxStringBytes) { return Context.Fail("Archive object path limit exceeded"); }
            if (Staged.FindObject(Path)) { return Context.Fail("Duplicate archive object path"); }
            LObject* Object = Class->NewInstance(Staged, Outer, Name, static_cast<EObjectFlags>(Flags));
            if (!Object || Object->GetClass() != Class) { return Context.Fail("Archive class factory returned an incompatible object"); }
            Object->ObjectGuid = Guid;
            Records.push_back({Object, Class, Payload, OuterDepth});
        }
        if (!Reader.AtEnd()) { return Context.Fail("Trailing bytes in binary object archive"); }
        Context.LoadReference = [&](uint32 Id) -> LObject* {
            return Id > 0 && Id <= Records.size() ? Records[Id - 1].Object : nullptr;
        };
        for (const FLoadRecord& Record : Records) {
            FBinaryReader Properties(Context, Record.Payload, 1);
            if (!Properties.IsOk() || !Properties.ReadStruct(*Record.Class, Record.Object)) { return false; }
            if (!Properties.AtEnd()) { return Context.Fail("Trailing bytes in archive object payload"); }
        }
        std::lock_guard<std::mutex> Lock(Registry.Mutex);
        for (const auto& Entry : Registry.Objects) {
            if (Staged.Objects.contains(Entry.first)) { return Context.Fail("Archive destination path conflict"); }
            if (Guids.contains(Entry.second->GetObjectGuid())) { return Context.Fail("Archive destination GUID conflict"); }
        }
        // Transfer ownership without moving objects, keeping every fixed-up pointer valid.
        Registry.CancelCollectionLocked();
        Registry.Objects.merge(Staged.Objects);
        return true;
    }();
    OutError = Context.Error;
    return bLoaded;
}

bool FBinaryObjectArchive::SaveFile(const LString& Path, const FObjectRegistry& Registry, LString& OutError,
                                   const FArchiveLimits& Limits) {
    TArray<uint8> Data;
    if (!Save(Registry, Data, OutError, Limits)) { return false; }
    if (!FPlatformFile::WriteFile(Path, Data)) { OutError = "Could not write binary object archive"; return false; }
    return true;
}

bool FBinaryObjectArchive::LoadFile(const LString& Path, FObjectRegistry& Registry, LString& OutError,
                                   const FArchiveLimits& Limits) {
    const int64 Size = FPlatformFile::FileSize(Path);
    if (Size < 0 || static_cast<uint64>(Size) > Limits.MaxBytes) {
        OutError = "Binary object archive is missing or exceeds the byte limit";
        return false;
    }
    TArray<uint8> Data;
    if (!FPlatformFile::ReadFile(Path, Data)) { OutError = "Could not read binary object archive"; return false; }
    return Load(Data, Registry, OutError, Limits);
}
