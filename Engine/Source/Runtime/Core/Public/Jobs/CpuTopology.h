#pragma once

#include "Containers/Array.h"
#include "CoreTypes.h"

/** Rough class of a CPU core on big.LITTLE style chips. */
enum class ECoreClass : uint8 {
    Performance,  ///< big / prime / gold cores (or every core on a symmetric CPU)
    Efficiency    ///< the slowest cluster, only when at least two speeds exist
};

struct FCpuCore {
    int32 Index = 0;        ///< logical CPU number (the N in cpuN)
    int64 Capacity = 0;     ///< cpu_capacity or max frequency from sysfs, 0 when unknown
    ECoreClass Class = ECoreClass::Performance;
};

/**
 * Description of the CPU cores and which of them are "little" cores.
 *
 * Rule: when at least two different capacity values are known, every core with the lowest value
 * is an Efficiency core and all others are Performance cores. Cores with unknown capacity
 * (0, for example offline cores) count as Performance. On a symmetric CPU all cores are
 * Performance.
 */
class FCpuTopology {
public:
    /** Builds the topology from one capacity value per core (index in the array = CPU number). */
    static FCpuTopology FromCapacities(const TArray<int64>& Capacities);

    /**
     * Reads <SysfsRoot>/cpuN/cpu_capacity, or cpuN/cpufreq/cpuinfo_max_freq when that is
     * missing, for N = 0, 1, 2... until a cpuN folder is missing. If no cpuN folder exists at
     * all (not Linux/Android, or sysfs is hidden) it falls back to the hardware thread count
     * and treats every core as Performance.
     */
    static FCpuTopology Detect(const char* SysfsRoot = "/sys/devices/system/cpu");

    int32 NumCores() const { return Cores.Num(); }
    int32 NumPerformanceCores() const { return CountClass(ECoreClass::Performance); }
    int32 NumEfficiencyCores() const { return CountClass(ECoreClass::Efficiency); }
    bool HasEfficiencyCores() const { return NumEfficiencyCores() > 0; }

    /** CPU numbers of all cores of one class, ascending. */
    TArray<int32> GetCoreIndices(ECoreClass Class) const;

    const TArray<FCpuCore>& GetCores() const { return Cores; }

private:
    int32 CountClass(ECoreClass Class) const;

    TArray<FCpuCore> Cores;
};
