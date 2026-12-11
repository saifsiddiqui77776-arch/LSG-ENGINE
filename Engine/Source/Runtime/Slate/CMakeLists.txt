add_library(LSGSlate STATIC
  Private/Widget.cpp Private/Panels.cpp Private/Controls.cpp
  Private/VirtualViews.cpp Private/Application.cpp Private/Commands.cpp Private/Gallery.cpp)
target_include_directories(LSGSlate PUBLIC Public)
target_link_libraries(LSGSlate PUBLIC LSGCore)
target_compile_features(LSGSlate PUBLIC cxx_std_20)
target_compile_options(LSGSlate PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
set_target_properties(LSGSlate PROPERTIES POSITION_INDEPENDENT_CODE ON)
