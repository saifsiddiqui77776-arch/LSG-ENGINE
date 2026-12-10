add_executable(LSGCoreTests CoreTests.cpp ContainerTests.cpp HashTests.cpp SparseArrayTests.cpp SetTests.cpp MapTests.cpp VariantTests.cpp StringTests.cpp NameTests.cpp DelegateTests.cpp MathTests.cpp Math3DTests.cpp GuidTests.cpp TimeTests.cpp TimerTests.cpp StatsTests.cpp MemoryTests.cpp AllocatorTests.cpp
  ParseTests.cpp CpuTopologyTests.cpp JobSystemTests.cpp PlatformFileTests.cpp VirtualFileSystemTests.cpp AsyncFileIOTests.cpp ConfigFileTests.cpp ConsoleTests.cpp CommandLineTests.cpp ObjectTests.cpp ReflectionTests.cpp ReflectionMacroTests.cpp)
target_link_libraries(LSGCoreTests PRIVATE LSGCore GTest::gtest_main)
include(../../../Programs/HeaderTool/HeaderTool.cmake)
target_sources(LSGCoreTests PRIVATE HeaderToolTests.cpp ObjectReferenceTests.cpp GarbageCollectionTests.cpp BinaryArchiveTests.cpp JsonObjectArchiveTests.cpp ObjectModificationTests.cpp)
lsg_generate_reflection(LSGCoreTests HeaderToolFixture HeaderToolFixture.h)
target_compile_options(LSGCoreTests PRIVATE -Wall -Wextra -Werror)
add_test(NAME LSGCoreTests COMMAND LSGCoreTests)
