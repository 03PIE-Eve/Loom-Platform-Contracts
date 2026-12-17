# Windows 原生插件始终由正式 SDK 校验工具链。便携测试可以事先提供同一份源码的 Core。
if(WIN32 OR NOT TARGET PluginRuntime::Core)
    include(CMakeFindDependencyMacro)
    find_dependency(PluginRuntime 0.5.0 EXACT CONFIG COMPONENTS Core)
endif()
include("${CMAKE_CURRENT_LIST_DIR}/LoomPlatformTargets.cmake")
