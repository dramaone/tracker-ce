cmake_minimum_required(VERSION 3.20)
project(DRAMA1DesktopAudioBridge LANGUAGES C CXX)

set(DRAMA1_CORE_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../core)

add_library(drama1_audio_bridge
    audio/FixedBlockAudioBridge.cpp
    platform/DesktopFileSystem.cpp
    platform/DesktopPlatform.cpp
)
target_include_directories(drama1_audio_bridge PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/audio
    ${CMAKE_CURRENT_SOURCE_DIR}/platform
    ${DRAMA1_CORE_ROOT}/include
)
target_compile_features(drama1_audio_bridge PUBLIC cxx_std_17)
target_compile_definitions(drama1_audio_bridge PUBLIC PLATFORM_DESKTOP=1)

# Compile the original firmware translation units as an object target first.
# This deliberately stops short of linking the full device application: the
# remaining UI and hardware services will be brought across in later stages.
add_library(drama1_firmware_core_compile OBJECT
    ${DRAMA1_CORE_ROOT}/source/Tracker.cpp
    ${DRAMA1_CORE_ROOT}/source/mtSequencer.cpp
    ${DRAMA1_CORE_ROOT}/source/mtSequencer_patternEdit.cpp
    ${DRAMA1_CORE_ROOT}/source/mtStructs.cpp
    ${DRAMA1_CORE_ROOT}/source/mtConfig.cpp
    ${DRAMA1_CORE_ROOT}/source/mtEnvelopeGenerator.cpp
    ${DRAMA1_CORE_ROOT}/source/mtSliceDetector.cpp
    ${DRAMA1_CORE_ROOT}/source/mtSliceManager.cpp
    ${DRAMA1_CORE_ROOT}/source/SdStream.cpp
    ${DRAMA1_CORE_ROOT}/source/wavHeaderReader.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/fileManagerInstrument.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/mtFileManagerOldVersionRecovery.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/instrumentFileValidation.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/mtAudioEngine.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/mtAudioSequencer.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/mtAudioNoteOnHandle.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/mtAudioUpdateHandle.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/AudioVoice.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/AudioInput.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/AudioOutput.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/MixerAndFxs.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/VoiceStreamManager.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/ExportQueues.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/MasterEnhancer/mtAutoVolumeControl.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/MasterEnhancer/mtBassEnhance.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/MasterEnhancer/mtFiveBandsGraphicEqualizer.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/MasterEnhancer/mtMasterEnhancer.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/MasterEnhancer/mtSurroundSound.cpp
)
file(GLOB DRAMA1_FILE_MANAGER_SOURCES CONFIGURE_DEPENDS
    ${DRAMA1_CORE_ROOT}/FileManager/*.cpp
)
list(REMOVE_ITEM DRAMA1_FILE_MANAGER_SOURCES
    ${DRAMA1_CORE_ROOT}/FileManager/fileManagerInstrument.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/mtFileManagerOldVersionRecovery.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/instrumentFileValidation.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/fileManagerExportToMod.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/fileManagerImportIt.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/fileManagerImportMod.cpp
    ${DRAMA1_CORE_ROOT}/FileManager/fileManagerExport.cpp
)
file(GLOB DRAMA1_AUDIO_LIBRARY_SOURCES CONFIGURE_DEPENDS
    ${DRAMA1_CORE_ROOT}/libs/Audio/*.cpp
)
list(REMOVE_ITEM DRAMA1_AUDIO_LIBRARY_SOURCES
    ${DRAMA1_CORE_ROOT}/libs/Audio/spi_interrupt.cpp
)
file(GLOB DRAMA1_EFFECTOR_SOURCES CONFIGURE_DEPENDS
    ${DRAMA1_CORE_ROOT}/effector/*.cpp
)
list(REMOVE_ITEM DRAMA1_EFFECTOR_SOURCES
    ${DRAMA1_CORE_ROOT}/effector/ptfx_loader.cpp
    ${DRAMA1_CORE_ROOT}/effector/ptfx_manager.cpp
)
# These two legacy C translation units are C-compatible but pull MSVC's
# C++ standard-library configuration through the firmware headers on VS 2026.
# Compile them as C++ so the MSVC STL sees the expected compiler mode.
set_source_files_properties(
    ${DRAMA1_CORE_ROOT}/libs/Audio/data_waveforms.c
    ${DRAMA1_CORE_ROOT}/libs/Audio/utility/sqrt_integer.c
    PROPERTIES LANGUAGE CXX
)

target_sources(drama1_firmware_core_compile PRIVATE
    ${DRAMA1_FILE_MANAGER_SOURCES}
    ${DRAMA1_EFFECTOR_SOURCES}
    ${DRAMA1_AUDIO_LIBRARY_SOURCES}
    ${DRAMA1_CORE_ROOT}/source/Profiler.cpp
    ${DRAMA1_CORE_ROOT}/source/Recorder.cpp
    ${DRAMA1_CORE_ROOT}/libs/ElapsedMillis/elapsedMillis.cpp
    ${DRAMA1_CORE_ROOT}/libs/Audio/data_waveforms.c
    platform/DesktopFirmwareGlobals.cpp
    platform/DesktopFileManagerStubs.cpp
    platform/DesktopMidiAdapter.cpp
    ${DRAMA1_CORE_ROOT}/libs/Audio/utility/sqrt_integer.c
    ${DRAMA1_CORE_ROOT}/source/mtWavetableEnvelopes.cpp
    ${DRAMA1_CORE_ROOT}/source/util_math.cpp
    ${DRAMA1_CORE_ROOT}/source/util_string.cpp
    ${DRAMA1_CORE_ROOT}/source/scales.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/SynthVoice.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/mtAudioPerformanceMode.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/padToBeatNoteConverter.cpp
    ${DRAMA1_CORE_ROOT}/AudioEngine/ConstantValues/convertOldFileVersionVolume.cpp
)

target_compile_features(drama1_firmware_core_compile PRIVATE cxx_std_20)
target_compile_definitions(drama1_firmware_core_compile PRIVATE PLATFORM_DESKTOP=1)
target_include_directories(drama1_firmware_core_compile PRIVATE
    ${DRAMA1_CORE_ROOT}/include
    ${DRAMA1_CORE_ROOT}/config
    ${DRAMA1_CORE_ROOT}/source
    ${DRAMA1_CORE_ROOT}/synth
    ${DRAMA1_CORE_ROOT}/libs
    ${DRAMA1_CORE_ROOT}/libs/Audio
    ${DRAMA1_CORE_ROOT}/libs/Audio/utility
    ${DRAMA1_CORE_ROOT}/libs/Audio/Polyverb
    ${DRAMA1_CORE_ROOT}/libs/ElapsedMillis
    ${DRAMA1_CORE_ROOT}/libs/SerialFlash
    ${DRAMA1_CORE_ROOT}/libs/SPI
    ${DRAMA1_CORE_ROOT}/libs/FT812
    ${DRAMA1_CORE_ROOT}/libs/fonts
    ${DRAMA1_CORE_ROOT}/libs/NewDisplay
    ${DRAMA1_CORE_ROOT}/interface
    ${DRAMA1_CORE_ROOT}/effector
    ${DRAMA1_CORE_ROOT}/FileManager
    ${DRAMA1_CORE_ROOT}/Exporter
    ${DRAMA1_CORE_ROOT}/AudioEngine
    ${DRAMA1_CORE_ROOT}/AudioEngine/ConstantValues
    ${DRAMA1_CORE_ROOT}/AudioEngine/MasterEnhancer
    ${CMAKE_CURRENT_SOURCE_DIR}/platform
    ${CMAKE_CURRENT_SOURCE_DIR}/../util/include
    ${CMAKE_CURRENT_SOURCE_DIR}/../util/3rdparty
    ${CMAKE_CURRENT_SOURCE_DIR}/../synth/include
)
if(MSVC)
    target_compile_options(drama1_firmware_core_compile PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/W4>
        $<$<COMPILE_LANGUAGE:CXX>:/FIcassert>
        $<$<COMPILE_LANGUAGE:CXX>:/Gy>
        $<$<COMPILE_LANGUAGE:CXX>:/Gw>
    )
else()
    target_compile_options(drama1_firmware_core_compile PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:-Wall>
        $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
        $<$<COMPILE_LANGUAGE:CXX>:-include>
        $<$<COMPILE_LANGUAGE:CXX>:cassert>
        $<$<COMPILE_LANGUAGE:CXX>:-ffunction-sections>
        $<$<COMPILE_LANGUAGE:CXX>:-fdata-sections>
    )
endif()

# Link the compiled original firmware objects into a desktop core library.
add_library(drama1_firmware_core STATIC
    $<TARGET_OBJECTS:drama1_firmware_core_compile>
)
target_link_libraries(drama1_firmware_core PUBLIC drama1_audio_bridge)
target_compile_features(drama1_firmware_core PUBLIC cxx_std_20)
target_compile_definitions(drama1_firmware_core PUBLIC PLATFORM_DESKTOP=1)
target_include_directories(drama1_firmware_core PUBLIC
    ${DRAMA1_CORE_ROOT}/include
    ${DRAMA1_CORE_ROOT}/config
    ${DRAMA1_CORE_ROOT}/source
    ${DRAMA1_CORE_ROOT}/synth
    ${DRAMA1_CORE_ROOT}/libs
    ${DRAMA1_CORE_ROOT}/libs/Audio
    ${DRAMA1_CORE_ROOT}/libs/Audio/utility
    ${DRAMA1_CORE_ROOT}/libs/Audio/Polyverb
    ${DRAMA1_CORE_ROOT}/libs/ElapsedMillis
    ${DRAMA1_CORE_ROOT}/libs/NewDisplay
    ${DRAMA1_CORE_ROOT}/interface
    ${DRAMA1_CORE_ROOT}/effector
    ${DRAMA1_CORE_ROOT}/FileManager
    ${DRAMA1_CORE_ROOT}/AudioEngine
    ${DRAMA1_CORE_ROOT}/AudioEngine/ConstantValues
    ${DRAMA1_CORE_ROOT}/AudioEngine/MasterEnhancer
)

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

    add_executable(drama1_core_smoke_test tests/TrackerCoreSmokeTest.cpp)
    target_link_libraries(drama1_core_smoke_test PRIVATE drama1_firmware_core)
    if(MSVC)
        target_link_options(drama1_core_smoke_test PRIVATE /OPT:REF)
    else()
        target_link_options(drama1_core_smoke_test PRIVATE -Wl,--gc-sections)
    endif()
    add_test(NAME drama1_core_smoke_test COMMAND drama1_core_smoke_test)
endif()
