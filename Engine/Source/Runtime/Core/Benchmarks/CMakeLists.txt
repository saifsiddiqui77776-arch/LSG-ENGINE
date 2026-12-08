add_executable(LSGCoreBench CoreBenchmarks.cpp)
target_link_libraries(LSGCoreBench PRIVATE LSGCore)
target_compile_options(LSGCoreBench PRIVATE -Wall -Wextra -Werror)
