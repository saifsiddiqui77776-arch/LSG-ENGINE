add_library(LSGRHI STATIC
  Private/RHITypes.cpp
  Private/RenderGraph.cpp
  Private/LitCubeScene.cpp
  Private/LiveShaderReload.cpp
  Private/ShaderProgramCache.cpp
  Private/GlobalShaders.cpp
  Private/GlobalImagePass.cpp
  Private/ShaderAcceptance.cpp
)
target_include_directories(LSGRHI PUBLIC Public)
target_compile_features(LSGRHI PUBLIC cxx_std_20)
target_compile_options(LSGRHI PRIVATE -Wall -Wextra -Werror -fno-exceptions -fno-rtti)
target_link_libraries(LSGRHI PUBLIC LSGCore LSGShaderRuntime PRIVATE LSGShaders)
set_target_properties(LSGRHI PROPERTIES POSITION_INDEPENDENT_CODE ON)
