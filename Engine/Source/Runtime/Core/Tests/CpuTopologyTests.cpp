#include <gtest/gtest.h>

#include "Files/PlatformFile.h"
#include "Jobs/CpuTopology.h"
#include "TempDir.h"

namespace {

void MakeCore(const FTempDir& Dir, int Index, const char* CapacityFile, const char* Value, bool bFreq = false) {
    const LString Core = Dir.File(*("cpu" + LString::FromInt(Index)));
    FPlatformFile::CreateDirectory(Core);
    if (CapacityFile != nullptr) {
        const LString Path = bFreq ? FPlatformFile::CombinePaths(Core, "cpufreq/cpuinfo_max_freq")
                                   : FPlatformFile::CombinePaths(Core, CapacityFile);
        FPlatformFile::WriteStringToFile(Path, Value);
    }
}

}  // namespace

TEST(CpuTopology, SymmetricCpuHasOnlyPerformanceCores) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({1024, 1024, 1024, 1024});
    EXPECT_EQ(Topology.NumCores(), 4);
    EXPECT_EQ(Topology.NumPerformanceCores(), 4);
    EXPECT_EQ(Topology.NumEfficiencyCores(), 0);
    EXPECT_FALSE(Topology.HasEfficiencyCores());
}

TEST(CpuTopology, TwoClustersSplitAtLowestValue) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({400, 400, 400, 400, 1024, 1024, 1024, 1024});
    EXPECT_EQ(Topology.NumEfficiencyCores(), 4);
    EXPECT_EQ(Topology.NumPerformanceCores(), 4);
    const TArray<int32> Little = Topology.GetCoreIndices(ECoreClass::Efficiency);
    ASSERT_EQ(Little.Num(), 4);
    EXPECT_EQ(Little[0], 0);
    EXPECT_EQ(Little[3], 3);
    const TArray<int32> Big = Topology.GetCoreIndices(ECoreClass::Performance);
    ASSERT_EQ(Big.Num(), 4);
    EXPECT_EQ(Big[0], 4);
}

TEST(CpuTopology, ThreeClustersOnlyLowestIsEfficiency) {
    // 4 little + 3 gold + 1 prime, like many flagship phones.
    const FCpuTopology Topology =
        FCpuTopology::FromCapacities({300, 300, 300, 300, 700, 700, 700, 1024});
    EXPECT_EQ(Topology.NumEfficiencyCores(), 4);
    EXPECT_EQ(Topology.NumPerformanceCores(), 4);
}

TEST(CpuTopology, UnknownCapacityCountsAsPerformance) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({0, 300, 1024, 0});
    EXPECT_EQ(Topology.NumEfficiencyCores(), 1);
    EXPECT_EQ(Topology.NumPerformanceCores(), 3);
    EXPECT_EQ(Topology.GetCores()[0].Class, ECoreClass::Performance);
    EXPECT_EQ(Topology.GetCores()[1].Class, ECoreClass::Efficiency);
}

TEST(CpuTopology, AllUnknownIsAllPerformance) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({0, 0, 0});
    EXPECT_EQ(Topology.NumPerformanceCores(), 3);
    EXPECT_EQ(Topology.NumEfficiencyCores(), 0);
}

TEST(CpuTopology, SingleCore) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({1024});
    EXPECT_EQ(Topology.NumCores(), 1);
    EXPECT_EQ(Topology.NumEfficiencyCores(), 0);
}

TEST(CpuTopology, EmptyInput) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities(TArray<int64>());
    EXPECT_EQ(Topology.NumCores(), 0);
    EXPECT_FALSE(Topology.HasEfficiencyCores());
}

TEST(CpuTopology, CoresKeepCapacityAndIndex) {
    const FCpuTopology Topology = FCpuTopology::FromCapacities({250, 900});
    EXPECT_EQ(Topology.GetCores()[1].Index, 1);
    EXPECT_EQ(Topology.GetCores()[1].Capacity, 900);
}

TEST(CpuTopology, DetectReadsCpuCapacityFiles) {
    FTempDir Dir;
    MakeCore(Dir, 0, "cpu_capacity", "300\n");
    MakeCore(Dir, 1, "cpu_capacity", "300\n");
    MakeCore(Dir, 2, "cpu_capacity", "1024\n");
    MakeCore(Dir, 3, "cpu_capacity", "1024\n");
    FPlatformFile::CreateDirectory(Dir.File("cpufreq"));  // not a cpuN folder, must be ignored
    const FCpuTopology Topology = FCpuTopology::Detect(*Dir.GetPath());
    EXPECT_EQ(Topology.NumCores(), 4);
    EXPECT_EQ(Topology.NumEfficiencyCores(), 2);
    EXPECT_EQ(Topology.NumPerformanceCores(), 2);
}

TEST(CpuTopology, DetectFallsBackToMaxFrequency) {
    FTempDir Dir;
    MakeCore(Dir, 0, "x", "1800000\n", true);
    MakeCore(Dir, 1, "x", "1800000\n", true);
    MakeCore(Dir, 2, "x", "2900000\n", true);
    const FCpuTopology Topology = FCpuTopology::Detect(*Dir.GetPath());
    EXPECT_EQ(Topology.NumCores(), 3);
    EXPECT_EQ(Topology.NumEfficiencyCores(), 2);
}

TEST(CpuTopology, DetectCorePrefersCapacityOverFrequency) {
    FTempDir Dir;
    MakeCore(Dir, 0, "cpu_capacity", "500\n");
    FPlatformFile::WriteStringToFile(Dir.File("cpu0/cpufreq/cpuinfo_max_freq"), "9999999\n");
    const FCpuTopology Topology = FCpuTopology::Detect(*Dir.GetPath());
    ASSERT_EQ(Topology.NumCores(), 1);
    EXPECT_EQ(Topology.GetCores()[0].Capacity, 500);
}

TEST(CpuTopology, DetectCoreWithoutFilesHasUnknownCapacity) {
    FTempDir Dir;
    MakeCore(Dir, 0, nullptr, "");
    MakeCore(Dir, 1, "cpu_capacity", "100\n");
    const FCpuTopology Topology = FCpuTopology::Detect(*Dir.GetPath());
    ASSERT_EQ(Topology.NumCores(), 2);
    EXPECT_EQ(Topology.GetCores()[0].Capacity, 0);
    EXPECT_EQ(Topology.GetCores()[0].Class, ECoreClass::Performance);
}

TEST(CpuTopology, DetectMissingRootUsesHardwareThreadCount) {
    const FCpuTopology Topology = FCpuTopology::Detect("/definitely/not/here");
    EXPECT_GE(Topology.NumCores(), 1);
    EXPECT_EQ(Topology.NumEfficiencyCores(), 0);
}

TEST(CpuTopology, DetectRealSystemIsConsistent) {
    const FCpuTopology Topology = FCpuTopology::Detect();
    EXPECT_GE(Topology.NumCores(), 1);
    EXPECT_EQ(Topology.NumCores(), Topology.NumPerformanceCores() + Topology.NumEfficiencyCores());
    EXPECT_GE(Topology.NumPerformanceCores(), 1);
}
