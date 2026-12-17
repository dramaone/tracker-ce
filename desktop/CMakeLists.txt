cmake_minimum_required(VERSION 3.20)
project(DRAMA1DesktopAudioBridge LANGUAGES CXX)

add_library(drama1_audio_bridge
    audio/FixedBlockAudioBridge.cpp
    platform/DesktopFileSystem.cpp
    platform/DesktopPlatform.cpp
)
target_include_directories(drama1_audio_bridge PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/audio
    ${CMAKE_CURRENT_SOURCE_DIR}/platform
    ${CMAKE_CURRENT_SOURCE_DIR}/../core/include
)
target_compile_features(drama1_audio_bridge PUBLIC cxx_std_17)
target_compile_definitions(drama1_audio_bridge PUBLIC PLATFORM_DESKTOP=1)

option(DRAMA1_BUILD_BRIDGE_TESTS "Build standalone audio bridge tests" ON)
if(DRAMA1_BUILD_BRIDGE_TESTS)
    enable_testing()
    add_executable(drama1_audio_bridge_tests
        audio/tests/FixedBlockAudioBridgeTests.cpp
        audio/tests/TrackerAudioCallbackTests.cpp
        platform/tests/DesktopFileSystemTests.cpp
        platform/tests/DesktopPlatformTests.cpp
    )
    target_link_libraries(drama1_audio_bridge_tests PRIVATE drama1_audio_bridge)
    add_test(NAME drama1_audio_bridge_tests COMMAND drama1_audio_bridge_tests)
endif()
