include(SlateDependencies.cmake)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../../../Content/Slate/LSGDark.theme.json" LSG_THEME_JSON)
configure_file(SlateThemeData.h.in Generated/SlateThemeData.h @ONLY)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../../../Shaders/Slate.vert" LSG_SLATE_VERTEX)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../../../Shaders/Slate.frag" LSG_SLATE_FRAGMENT)
configure_file(SlateShaderData.h.in Generated/SlateShaderData.h @ONLY)
add_library(LSGSlate STATIC
  Private/Widget.cpp Private/Panels.cpp Private/Controls.cpp
  Private/VirtualViews.cpp Private/Application.cpp Private/Commands.cpp Private/Gallery.cpp
  Private/SlateText.cpp Private/SlateStyle.cpp Private/SlateBatcher.cpp Private/SlateRenderer.cpp Private/SlateIcons.cpp
  Private/TabManager.cpp Private/Docking.cpp Private/DockingDemo.cpp)
target_include_directories(LSGSlate PUBLIC Public)
target_include_directories(LSGSlate PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/Generated")
target_compile_definitions(LSGSlate PRIVATE JSON_NOEXCEPTION)
target_link_libraries(LSGSlate PUBLIC LSGCore LSGRHI LSGShaderRuntime PRIVATE freetype harfbuzz SheenBidi nlohmann_json::nlohmann_json)
target_compile_features(LSGSlate PUBLIC cxx_std_20)
target_compile_options(LSGSlate PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
set_target_properties(LSGSlate PROPERTIES POSITION_INDEPENDENT_CODE ON)
