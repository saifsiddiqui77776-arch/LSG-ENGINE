#include "Stats.h"

#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

namespace {

struct FRegistryData {
    std::mutex Mutex;
    std::vector<FStatCounter*> Counters;
};

/** Leaked on purpose: counters may be destroyed during static destruction. */
FRegistryData& GetRegistryData() {
    static FRegistryData* Data = new FRegistryData();
    return *Data;
}

bool SnapshotLess(const FStatSnapshot& A, const FStatSnapshot& B) {
    const int GroupOrder = std::strcmp(A.Group, B.Group);
    if (GroupOrder != 0) {
        return GroupOrder < 0;
    }
    return std::strcmp(A.Name, B.Name) < 0;
}

}  // namespace

FStatCounter::FStatCounter(const char* InName, const char* InGroup)
    : Name(InName != nullptr ? InName : "None"), Group(InGroup != nullptr ? InGroup : "None") {
    FRegistryData& Data = GetRegistryData();
    std::lock_guard<std::mutex> Lock(Data.Mutex);
    Data.Counters.push_back(this);
}

FStatCounter::~FStatCounter() {
    FRegistryData& Data = GetRegistryData();
    std::lock_guard<std::mutex> Lock(Data.Mutex);
    auto It = std::find(Data.Counters.begin(), Data.Counters.end(), this);
    if (It != Data.Counters.end()) {
        Data.Counters.erase(It);
    }
}

int32 FStatRegistry::Count() {
    FRegistryData& Data = GetRegistryData();
    std::lock_guard<std::mutex> Lock(Data.Mutex);
    return static_cast<int32>(Data.Counters.size());
}

FStatCounter* FStatRegistry::Find(const char* Name) {
    if (Name == nullptr) {
        return nullptr;
    }
    FRegistryData& Data = GetRegistryData();
    std::lock_guard<std::mutex> Lock(Data.Mutex);
    for (FStatCounter* Counter : Data.Counters) {
        if (std::strcmp(Counter->GetName(), Name) == 0) {
            return Counter;
        }
    }
    return nullptr;
}

TArray<FStatSnapshot> FStatRegistry::Snapshot() {
    std::vector<FStatSnapshot> Copy;
    {
        FRegistryData& Data = GetRegistryData();
        std::lock_guard<std::mutex> Lock(Data.Mutex);
        Copy.reserve(Data.Counters.size());
        for (const FStatCounter* Counter : Data.Counters) {
            FStatSnapshot Item;
            Item.Name = Counter->GetName();
            Item.Group = Counter->GetGroup();
            Item.Value = Counter->Get();
            Item.Peak = Counter->GetPeak();
            Copy.push_back(Item);
        }
    }
    std::sort(Copy.begin(), Copy.end(), SnapshotLess);

    TArray<FStatSnapshot> Result;
    Result.Reserve(static_cast<int32>(Copy.size()));
    for (const FStatSnapshot& Item : Copy) {
        Result.Add(Item);
    }
    return Result;
}

void FStatRegistry::ResetAll(const char* Group) {
    FRegistryData& Data = GetRegistryData();
    std::lock_guard<std::mutex> Lock(Data.Mutex);
    for (FStatCounter* Counter : Data.Counters) {
        if (Group == nullptr || std::strcmp(Counter->GetGroup(), Group) == 0) {
            Counter->Reset();
        }
    }
}

void FStatRegistry::Log(const FLogCategory& Category) {
    const TArray<FStatSnapshot> Items = Snapshot();
    for (const FStatSnapshot& Item : Items) {
        LOG(Category, Display, "stat %s.%s value=%lld peak=%lld", Item.Group, Item.Name,
            static_cast<long long>(Item.Value), static_cast<long long>(Item.Peak));
    }
}
