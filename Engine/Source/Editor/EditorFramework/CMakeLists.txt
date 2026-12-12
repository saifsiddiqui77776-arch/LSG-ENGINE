add_library(LSGEditorFramework STATIC
  Private/Transactions.cpp Private/EditorServices.cpp Private/EditorShell.cpp)
target_include_directories(LSGEditorFramework PUBLIC Public)
target_link_libraries(LSGEditorFramework PUBLIC LSGCore LSGSlate)
target_compile_options(LSGEditorFramework PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
set_target_properties(LSGEditorFramework PROPERTIES POSITION_INDEPENDENT_CODE ON)
