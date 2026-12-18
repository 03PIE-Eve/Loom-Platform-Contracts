# 只分发 C++17 头和可重定位的导入目标。SDK 在消费端解析。
cmake_minimum_required(VERSION 3.21)
project(LoomPlatformContracts VERSION 1.2.0 LANGUAGES CXX)
include(CMakePackageConfigHelpers)

add_library(Contracts INTERFACE)
target_compile_features(Contracts INTERFACE cxx_std_17)
target_include_directories(Contracts INTERFACE
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>" "$<INSTALL_INTERFACE:include>")
target_link_libraries(Contracts INTERFACE "$<INSTALL_INTERFACE:PluginRuntime::Core>")

set(configDir lib/cmake/LoomPlatformContracts)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/LoomPlatformContractsConfigVersion.cmake"
    COMPATIBILITY ExactVersion ARCH_INDEPENDENT)
install(DIRECTORY include/ DESTINATION include)
install(TARGETS Contracts EXPORT LoomPlatformTargets)
install(EXPORT LoomPlatformTargets NAMESPACE Loom:: DESTINATION "${configDir}")
install(FILES LoomPlatformContractsConfig.cmake "${CMAKE_CURRENT_BINARY_DIR}/LoomPlatformContractsConfigVersion.cmake"
    DESTINATION "${configDir}")

include(CTest)
if(BUILD_TESTING)
    add_executable(descriptor_tests tests/descriptor.cpp)
    target_link_libraries(descriptor_tests PRIVATE Contracts)
    add_test(NAME contracts.descriptor COMMAND descriptor_tests)
endif()
