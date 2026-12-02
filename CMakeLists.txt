cmake_minimum_required(VERSION 3.20)
project(Ressac CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JUCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/JUCE CACHE PATH "Path to the JUCE 7.0.12 folder")
set(M ${JUCE_DIR}/modules)
option(RESSAC_SNAPSHOT "Linux UI snapshot harness" OFF)

set(JUCE_SRC
  ${M}/juce_core/juce_core.cpp
  ${M}/juce_events/juce_events.cpp
  ${M}/juce_data_structures/juce_data_structures.cpp
  ${M}/juce_graphics/juce_graphics.cpp
  ${M}/juce_gui_basics/juce_gui_basics.cpp
  ${M}/juce_gui_extra/juce_gui_extra.cpp
  ${M}/juce_audio_basics/juce_audio_basics.cpp
  ${M}/juce_audio_formats/juce_audio_formats.cpp
  ${M}/juce_audio_processors/juce_audio_processors.cpp)
if(NOT RESSAC_SNAPSHOT)
  list(APPEND JUCE_SRC ${M}/juce_audio_plugin_client/juce_audio_plugin_client_VST3.cpp)
endif()

add_library(jucelib OBJECT ${JUCE_SRC})
set(COMMON_OPTS -include ${CMAKE_SOURCE_DIR}/Source/JucePluginDefines.h -w)
target_compile_options(jucelib PRIVATE ${COMMON_OPTS})
target_compile_definitions(jucelib PUBLIC NDEBUG=1 $<$<BOOL:${RESSAC_SNAPSHOT}>:RESSAC_SNAPSHOT=1> $<$<BOOL:${RESSAC_SNAPSHOT}>:JUCE_MODAL_LOOPS_PERMITTED=1>)
target_include_directories(jucelib PUBLIC ${M} ${M}/juce_audio_processors/format_types/VST3_SDK)
set_target_properties(jucelib PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(PLUG_SRC Source/PluginProcessor.cpp Source/PluginEditor.cpp)
if(RESSAC_SNAPSHOT)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(DEPS REQUIRED freetype2 x11 xext)
  target_include_directories(jucelib PUBLIC ${DEPS_INCLUDE_DIRS})
  add_executable(snapshot ${PLUG_SRC} Source/Snapshot.cpp $<TARGET_OBJECTS:jucelib>)
  target_compile_options(snapshot PRIVATE ${COMMON_OPTS})
  target_compile_definitions(snapshot PRIVATE NDEBUG=1 RESSAC_SNAPSHOT=1 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_include_directories(snapshot PRIVATE ${M} ${DEPS_INCLUDE_DIRS})
  target_link_libraries(snapshot PRIVATE ${DEPS_LIBRARIES} dl pthread)
else()
  add_library(Ressac MODULE ${PLUG_SRC} $<TARGET_OBJECTS:jucelib>)
  target_compile_options(Ressac PRIVATE -include ${CMAKE_SOURCE_DIR}/Source/JucePluginDefines.h -Wall)
  target_compile_definitions(Ressac PRIVATE NDEBUG=1)
  target_include_directories(Ressac PRIVATE ${M} ${M}/juce_audio_processors/format_types/VST3_SDK)
  set_target_properties(Ressac PROPERTIES PREFIX "" SUFFIX ".vst3")
  target_link_options(Ressac PRIVATE -static -Wl,--gc-sections)
  target_link_libraries(Ressac PRIVATE comdlg32 ole32 oleaut32 imm32 shlwapi rpcrt4 winmm ws2_32 wsock32 wininet version uuid gdi32 user32 kernel32 advapi32 shell32 comctl32 dwrite dxgi d2d1)
endif()
