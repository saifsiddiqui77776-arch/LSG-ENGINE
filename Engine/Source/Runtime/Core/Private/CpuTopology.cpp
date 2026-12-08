#include "Jobs/CpuTopology.h"

#include <cstdio>
#include <filesystem>
#include <system_error>
#include <thread>

#include "Containers/LString.h"

namespace {

bool ReadInt64File(const LString& Path, int64& Out) {
    std::FILE* File = std::fopen(*Path, "r");
    if (File == nullptr) {
        return false;
    }
    long long Value = 0;
    const bool bOk = std::fscanf(File, "%lld", &Value) == 1;
    std::fclose(File);
    if (bOk) {
        Out = static_cast<int64>(Value);
    }
    return bOk;
}

bool DirectoryExists(const LString& Path) {
    std::error_code Error;
    return std::filesystem::is_directory(*Path, Error);
}

}  // namespace

FCpuTopology FCpuTopology::FromCapacities(const TArray<int64>& Capacities) {
    FCpuTopology Result;
    int64 MinKnown = 0;
    bool bHaveMin = false;
    bool bDifferent = false;
    for (const int64 Capacity : Capacities) {
        if (Capacity <= 0) {
            continue;
        }
        if (!bHaveMin) {
            MinKnown = Capacity;
            bHaveMin = true;
        } else if (Capacity != MinKnown) {
            bDifferent = true;
            if (Capacity < MinKnown) {
                MinKnown = Capacity;
            }
        }
    }
    for (int32 Index = 0; Index < Capacities.Num(); ++Index) {
        FCpuCore Core;
        Core.Index = Index;
        Core.Capacity = Capacities[Index] > 0 ? Capacities[Index] : 0;
        const bool bLittle = bDifferent && Core.Capacity > 0 && Core.Capacity == MinKnown;
        Core.Class = bLittle ? ECoreClass::Efficiency : ECoreClass::Performance;
        Result.Cores.Add(Core);
    }
    return Result;
}

FCpuTopology FCpuTopology::Detect(const char* SysfsRoot) {
    TArray<int64> Capacities;
    const LString Root(SysfsRoot != nullptr ? SysfsRoot : "");
    for (int32 Index = 0; Index < 256; ++Index) {
        const LString CoreDir = Root + "/cpu" + LString::FromInt(Index);
        if (!DirectoryExists(CoreDir)) {
            break;
        }
        int64 Capacity = 0;
        if (!ReadInt64File(CoreDir + "/cpu_capacity", Capacity)) {
            ReadInt64File(CoreDir + "/cpufreq/cpuinfo_max_freq", Capacity);
        }
        Capacities.Add(Capacity > 0 ? Capacity : 0);
    }
    if (Capacities.IsEmpty()) {
        int32 Count = static_cast<int32>(std::thread::hardware_concurrency());
        if (Count < 1) {
            Count = 1;
        }
        Capacities.SetNum(Count);
    }
    return FromCapacities(Capacities);
}

TArray<int32> FCpuTopology::GetCoreIndices(ECoreClass Class) const {
    TArray<int32> Result;
    for (const FCpuCore& Core : Cores) {
        if (Core.Class == Class) {
            Result.Add(Core.Index);
        }
    }
    return Result;
}

int32 FCpuTopology::CountClass(ECoreClass Class) const {
    int32 Count = 0;
    for (const FCpuCore& Core : Cores) {
        if (Core.Class == Class) {
            ++Count;
        }
    }
    return Count;
}
