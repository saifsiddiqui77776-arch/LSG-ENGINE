cmake_minimum_required(VERSION 3.22.1)
project(lsgengine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(game-activity REQUIRED CONFIG)
set(CMAKE_SHARED_LINKER_FLAGS
    "${CMAKE_SHARED_LINKER_FLAGS} -u Java_com_google_androidgamesdk_GameActivity_initializeNativeCode")

add_library(lsgengine SHARED main.cpp)
target_compile_options(lsgengine PRIVATE -Wall -Wextra -fno-exceptions -fno-rtti)
target_link_libraries(lsgengine game-activity::game-activity_static EGL GLESv3 android log)
