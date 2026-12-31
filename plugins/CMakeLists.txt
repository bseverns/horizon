cmake_minimum_required(VERSION 3.15)

# CMake 3.28+ yells about add_custom_command(TARGET ... DEPENDS) via CMP0175.
# JUCE still leans on that pattern, and we're not here to rewrite upstream.
# Pinning the policy to OLD keeps configure output focused on the fun parts
# (the DSP) instead of scolding us about someone else's arguments.
if(POLICY CMP0175)
  cmake_policy(SET CMP0175 OLD)
endif()
if(APPLE)
  set(_horizon_macos_target "${CMAKE_OSX_DEPLOYMENT_TARGET}")
  if(NOT _horizon_macos_target)
    # Keep the default target below macOS 15 so JUCE's helper-tool bootstrap
    # avoids APIs Apple has now marked unavailable there.
    set(_horizon_macos_target "11.0")
    if(CMAKE_OSX_ARCHITECTURES MATCHES "x86_64" OR CMAKE_HOST_SYSTEM_PROCESSOR STREQUAL "x86_64")
      set(_horizon_macos_target "10.15")
    endif()
  endif()

  set(CMAKE_OSX_DEPLOYMENT_TARGET "${_horizon_macos_target}" CACHE STRING
      "Minimum macOS version for Horizon JUCE desktop builds" FORCE)
  set(ENV{MACOSX_DEPLOYMENT_TARGET} "${_horizon_macos_target}")
endif()

project(HorizonPlugin VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
  juce
  GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
  GIT_TAG 8.0.0
)
FetchContent_MakeAvailable(juce)

option(JUCE_COPY_PLUGIN_AFTER_BUILD "Copy the plugin to the local plugin directory" ON)

set(horizon_formats VST3 Standalone)
if(APPLE)
  list(APPEND horizon_formats AU)
endif()

juce_add_plugin(HorizonJuce
  COMPANY_NAME "BSSoundStudio"
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  PLUGIN_MANUFACTURER_CODE Horz
  PLUGIN_CODE HzJc
  FORMATS ${horizon_formats}
  AU_MAIN_TYPE kAudioUnitType_Effect
  PRODUCT_NAME "Horizon"
)

if(APPLE)
  # Sign after JUCE copies PkgInfo, before optional installation.
  add_custom_command(TARGET HorizonJuce_AU POST_BUILD
    COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:HorizonJuce_AU>"
    COMMAND /usr/bin/codesign --verify --strict "$<TARGET_BUNDLE_DIR:HorizonJuce_AU>"
    VERBATIM)
endif()
if(JUCE_COPY_PLUGIN_AFTER_BUILD)
  juce_enable_copy_plugin_step(HorizonJuce)
endif()

target_sources(HorizonJuce PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginProcessor.h
  Source/PluginEditor.cpp
  Source/PluginEditor.h
  ../src/HorizonEngine.cpp
  ../src/host/HostHorizonProcessor.cpp
  ../src/host/HostHorizonProcessor.h
  ../src/AirEQ.cpp
  ../src/DynWidth.cpp
  ../src/LimiterLookahead.cpp
  ../src/MSMatrix.cpp
  ../src/ParamSmoother.cpp
  ../src/SoftSaturation.cpp
  ../src/TiltEQ.cpp
  ../src/TransientDetector.cpp
)

target_include_directories(HorizonJuce PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/Source
  ${CMAKE_CURRENT_SOURCE_DIR}/../src
  ${CMAKE_CURRENT_SOURCE_DIR}/../src/host
  ${CMAKE_CURRENT_SOURCE_DIR}/stubs
)

target_compile_definitions(HorizonJuce
  PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    # Skip JUCE's VST2-to-VST3 migration glue when the VST2 SDK isn't around.
    # This keeps the build portable on fresh macOS/Xcode setups while still
    # spitting out a VST3 and standalone app.
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(HorizonJuce PRIVATE juce::juce_audio_utils juce::juce_dsp)

include(CTest)
if(BUILD_TESTING)
  add_executable(horizon_plugin_contract)
  target_sources(horizon_plugin_contract PRIVATE ../tests/plugin_contract.cpp)
  target_include_directories(horizon_plugin_contract PRIVATE Source ../src ../src/host)
  target_compile_definitions(horizon_plugin_contract PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(horizon_plugin_contract PRIVATE HorizonJuce juce::juce_audio_utils juce::juce_dsp)
  add_test(NAME horizon_plugin_contract COMMAND horizon_plugin_contract)
endif()
