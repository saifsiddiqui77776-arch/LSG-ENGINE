add_library(LSGCore STATIC
  Private/Assert.cpp
  Private/Logging.cpp
  Private/Name.cpp
  Private/Stats.cpp
  Private/LMalloc.cpp
  Private/LinearAllocator.cpp
  Private/FrameAllocator.cpp
  Private/PoolAllocator.cpp
  Private/CpuTopology.cpp
  Private/JobSystem.cpp
  Private/PlatformFile.cpp
  Private/VirtualFileSystem.cpp
  Private/AsyncFileIO.cpp
  Private/ConfigFile.cpp
  Private/ConsoleManager.cpp
  Private/CommandLine.cpp
  Private/Objects/Object.cpp
  Private/Objects/ObjectModification.cpp
  Private/Reflection/Enum.cpp
  Private/Reflection/Property.cpp
  Private/Reflection/Struct.cpp
  Private/Reflection/Reflection.cpp
  Private/Reflection/NativeRegistration.cpp
  Private/Serialization/BinaryArchive.cpp
  Private/Serialization/ObjectArchive.cpp
  Private/Serialization/JsonObjectArchive.cpp)
target_include_directories(LSGCore PUBLIC Public)
target_compile_features(LSGCore PUBLIC cxx_std_20)
target_compile_options(LSGCore PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
if(ANDROID)
  target_link_libraries(LSGCore PUBLIC log)
else()
  find_package(Threads REQUIRED)
  target_link_libraries(LSGCore PUBLIC Threads::Threads)
endif()

if(LSG_BUILD_TESTS)
  add_subdirectory(Tests)
endif()

if(LSG_BUILD_BENCHMARKS)
  add_subdirectory(Benchmarks)
endif()
