cmake_minimum_required(VERSION 3.22)
project(LilSlam2LiteReleaseCandidate VERSION 3.8.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(BUILD_PLUGIN "Build native Lite plugin, standalone and qualification host" ON)
set(LITE_FORMATS "Standalone;VST3" CACHE STRING "Native formats")
set(JUCE_PATH "" CACHE PATH "Optional JUCE 8.0.6 source (copied privately)")
enable_testing()
if(MSVC)
  add_compile_definitions(NOMINMAX _USE_MATH_DEFINES)
endif()
function(strict_fp target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /fp:strict)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${target} PRIVATE -ffp-contract=off -fno-fast-math)
  endif()
endfunction()
add_executable(LiteNullTests Tests/LiteNullTests.cpp)
strict_fp(LiteNullTests)
add_test(NAME lite_bit_exact_against_4x_control COMMAND LiteNullTests)
add_test(NAME lite_120s_4x_stress COMMAND LiteNullTests --stress)
add_executable(LiteParametersTests Tests/LiteParametersTests.cpp)
strict_fp(LiteParametersTests)
add_test(NAME lite_parameter_defaults COMMAND LiteParametersTests)
# Independent extreme audit compares the pinned official engine, prior Lite,
# final 8x optimization, and optional lower-rate experimental cores.
add_executable(LiteLongStress Tests/Lite4LongStress.cpp)
strict_fp(LiteLongStress)
add_test(NAME lite_90s_4x_tail_recovery COMMAND LiteLongStress)
add_executable(Lite4ProductionAudit Tests/Lite4ProductionAudit.cpp)
strict_fp(Lite4ProductionAudit)
foreach(rate IN ITEMS 44100 48000 96000 192000)
  add_test(NAME lite_production4_exact_${rate} COMMAND Lite4ProductionAudit exact ${rate})
  add_test(NAME lite_selected4_tone_${rate} COMMAND Lite4ProductionAudit reproduce-audition ${rate})
endforeach()
add_executable(LiteNativeGuardModel Tests/LiteNativeGuardModel.cpp)
strict_fp(LiteNativeGuardModel)
add_test(NAME lite_original8_tonal_guard_model COMMAND LiteNativeGuardModel)
if(BUILD_PLUGIN)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  if(JUCE_PATH)
    set(PRIVATE_JUCE "${CMAKE_BINARY_DIR}/lite-private-juce")
    file(COPY "${JUCE_PATH}/" DESTINATION "${PRIVATE_JUCE}" PATTERN ".git" EXCLUDE)
    add_subdirectory("${PRIVATE_JUCE}" JUCE)
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
    set(PRIVATE_JUCE "${juce_SOURCE_DIR}")
  endif()
  if("Standalone" IN_LIST LITE_FORMATS)
    execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/Tools/EnableIndividualChannels.py" "${PRIVATE_JUCE}"
                    RESULT_VARIABLE CHANNEL_PATCH)
    if(NOT CHANNEL_PATCH EQUAL 0)
      message(FATAL_ERROR "Could not configure individual standalone audio channels")
    endif()
  endif()
  juce_add_plugin(LilSlam2LiteApp
    COMPANY_NAME "Slime Studios"
    BUNDLE_ID com.slimestudios.lilslam2.lite.release4x
    PLUGIN_MANUFACTURER_CODE SlSt
    PLUGIN_CODE Ls4F
    PRODUCT_NAME "Lil Slam2 Lite"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/lil_slam2_icon.png"
    FORMATS ${LITE_FORMATS}
    VST3_CATEGORIES Fx Distortion
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Lil Slam2 Lite needs your selected guitar audio input for live processing."
    NEEDS_WEB_BROWSER FALSE
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
  )
  juce_add_binary_data(LiteArtwork SOURCES Assets/LiteBackground.jpg)
  target_sources(LilSlam2LiteApp PRIVATE Source/Plugin.cpp)
  target_compile_definitions(LilSlam2LiteApp PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(LilSlam2LiteApp PRIVATE LiteArtwork juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
  strict_fp(LilSlam2LiteApp)
  # Private raw-4x qualification binary only. Never installed, packaged or published.
  juce_add_plugin(LilSlam2LiteReference4
    COMPANY_NAME "Slime Studios"
    BUNDLE_ID com.slimestudios.lilslam2.lite.reference4x
    PLUGIN_MANUFACTURER_CODE SlSt
    PLUGIN_CODE Lr4X
    PRODUCT_NAME "Lil Slam2 Lite 4x Reference"
    FORMATS VST3
    VST3_CATEGORIES Fx Distortion
    NEEDS_WEB_BROWSER FALSE
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
  )
  target_sources(LilSlam2LiteReference4 PRIVATE Source/Plugin.cpp)
  target_compile_definitions(LilSlam2LiteReference4 PRIVATE LITE_RAW4_REFERENCE=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
  target_link_libraries(LilSlam2LiteReference4 PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
  strict_fp(LilSlam2LiteReference4)
  juce_add_console_app(LiteNativeQualification PRODUCT_NAME "Lil Slam2 Lite Qualification")
  target_sources(LiteNativeQualification PRIVATE Tests/LiteNativeQualification.cpp)
  target_compile_definitions(LiteNativeQualification PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(LiteNativeQualification PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
  if(WIN32)
    target_link_libraries(LiteNativeQualification PRIVATE psapi)
  endif()
  strict_fp(LiteNativeQualification)
  juce_add_console_app(LiteNativeControls PRODUCT_NAME "Lil Slam2 Lite Controls Test")
  target_sources(LiteNativeControls PRIVATE Source/Plugin.cpp Tests/LiteNativeControls.cpp)
  target_compile_definitions(LiteNativeControls PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(LiteNativeControls PRIVATE LiteArtwork juce::juce_audio_utils juce::juce_recommended_config_flags)
  strict_fp(LiteNativeControls)
endif()
