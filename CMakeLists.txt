cmake_minimum_required(VERSION 3.22)
project(LilSlam2 VERSION 3.8.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
  add_compile_definitions(NOMINMAX _USE_MATH_DEFINES)
endif()

option(BUILD_PLUGIN "Build JUCE Standalone + VST3 plugin targets" ON)
option(LILSLAM2_BUILD_AU "Also build macOS AudioUnit (AU) component" OFF)
set(LIL_SLAM2_FORMATS "Standalone;VST3" CACHE STRING "JUCE targets to build")
set(JUCE_PATH "" CACHE PATH "Optional local JUCE source directory")

enable_testing()
option(LILSLAM_PERF_EXACT "Use the sequential FIR / original tanh fallback" OFF)


add_executable(death_dsp_tests Tests/EngineTests.cpp)
add_test(NAME dsp COMMAND death_dsp_tests)

add_executable(pure_tuner_tests Tests/plus_tuner.cpp)
target_include_directories(pure_tuner_tests PRIVATE Source)
add_test(NAME tuner COMMAND pure_tuner_tests)

add_executable(pure_bass_tests Tests/BassUpdateTests.cpp)
add_test(NAME bass_update COMMAND pure_bass_tests)

add_executable(pure_clip_visual_tests Tests/ClipVisualTests.cpp)
add_test(NAME clip_visual COMMAND pure_clip_visual_tests)

add_executable(pure_startup_visual_tests Tests/StartupVisualTests.cpp)
add_test(NAME startup_visual COMMAND pure_startup_visual_tests)

add_executable(pure_scream_tests Tests/HistoricalScreamTests.cpp)
add_test(NAME historical_scream COMMAND pure_scream_tests)

add_executable(pure_noise_tests Tests/NoiseTests.cpp)
add_test(NAME noise COMMAND pure_noise_tests)

add_executable(pure_headroom_tests Tests/HistoricalHeadroomTests.cpp)
add_test(NAME historical_headroom COMMAND pure_headroom_tests)

add_executable(pure_ab_render EXCLUDE_FROM_ALL Tests/ABRender.cpp)

add_executable(pure_input_tests Tests/HistoricalInputTests.cpp)
add_test(NAME historical_input_conditioning COMMAND pure_input_tests)

add_executable(pure_cabinet_tests Tests/HistoricalCabinetTests.cpp)
add_test(NAME historical_cabinet_voicing COMMAND pure_cabinet_tests)

add_executable(pure_forward_tests Tests/HistoricalForwardTests.cpp)
add_test(NAME historical_forward_voicing COMMAND pure_forward_tests)

add_executable(pure_song_cab_tests Tests/SongCabTests.cpp)
add_test(NAME song_cab_voicing COMMAND pure_song_cab_tests)

add_executable(pure_startup_preset_tests Tests/StartupPresetTests.cpp)
add_test(NAME startup_preset_and_spread COMMAND pure_startup_preset_tests)

add_executable(chugzilla_integrity_tests Tests/ChugzillaIntegrity.cpp)
add_test(NAME chugzilla_original_engine_integrity COMMAND chugzilla_integrity_tests)

add_executable(winter_motion_tests Tests/WinterMotionTests.cpp)
add_test(NAME winter_motion COMMAND winter_motion_tests)

add_executable(winter_master_tests Tests/WinterMasterTests.cpp)
add_test(NAME winter_master_stress COMMAND winter_master_tests)

add_executable(tone_master_tests Tests/ToneMasterTests.cpp)
add_test(NAME tone_master_live_path COMMAND tone_master_tests)
add_executable(tone_master_render EXCLUDE_FROM_ALL Tests/ToneMasterRender.cpp)

add_executable(studio_master_tests Tests/StudioMasterTests.cpp)
add_test(NAME studio_master_qualification COMMAND studio_master_tests)
add_executable(studio_master_render EXCLUDE_FROM_ALL Tests/StudioMasterRender.cpp)
add_executable(studio_candidate_audit EXCLUDE_FROM_ALL Tests/StudioCandidateAudit.cpp)

add_executable(studio_compressor_tests Tests/CompressorTests.cpp)
add_test(NAME studio_compressor COMMAND studio_compressor_tests)

if(BUILD_PLUGIN)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)

  if(JUCE_PATH)
    set(PB_PRIVATE_JUCE "${CMAKE_BINARY_DIR}/pb-private-juce")
    file(COPY "${JUCE_PATH}/" DESTINATION "${PB_PRIVATE_JUCE}" PATTERN ".git" EXCLUDE)
    add_subdirectory("${PB_PRIVATE_JUCE}" JUCE)
  else()
    include(FetchContent)
    FetchContent_Declare(
      JUCE
      GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
      GIT_TAG 8.0.6
      GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
    set(PB_PRIVATE_JUCE "${juce_SOURCE_DIR}")
  endif()

  if("Standalone" IN_LIST LIL_SLAM2_FORMATS)
    execute_process(
      COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/Tools/EnableIndividualChannels.py" "${PB_PRIVATE_JUCE}"
      RESULT_VARIABLE PB_CHANNEL_PATCH_STATUS
    )
    if(NOT PB_CHANNEL_PATCH_STATUS EQUAL 0)
      message(FATAL_ERROR "Could not enable individual standalone audio channels; stopping before installation.")
    endif()
  endif()

  set(LIL_SLAM2_ICON_ARGS "")
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/lil_slam2_icon.png")
    set(LIL_SLAM2_ICON_ARGS ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/lil_slam2_icon.png")
  endif()

  if(APPLE AND LILSLAM2_BUILD_AU)
    list(APPEND LIL_SLAM2_FORMATS AU)
  endif()

  set(LIL_SLAM2_WEBVIEW2_ARGS "")
  if(WIN32)
    if(NOT JUCE_WEBVIEW2_PACKAGE_LOCATION)
      include(FetchContent)
      FetchContent_Declare(
        WebView2NuGet
        URL "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/1.0.2903.40"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
      )
      FetchContent_MakeAvailable(WebView2NuGet)
      set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${webview2nuget_SOURCE_DIR}" CACHE PATH "Microsoft.Web.WebView2 NuGet package directory" FORCE)
    endif()
    set(LIL_SLAM2_WEBVIEW2_ARGS NEEDS_WEBVIEW2 TRUE)
  endif()

  juce_add_plugin(LilSlam2App
    COMPANY_NAME "Independent Audio"
    BUNDLE_ID com.independentaudio.lilslam2
    PLUGIN_MANUFACTURER_CODE InAu
    PLUGIN_CODE Lsl2
    FORMATS ${LIL_SLAM2_FORMATS}
    VST3_CATEGORIES Fx Distortion
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Lil Slam2 needs access to your selected guitar audio input for live processing."
    PRODUCT_NAME "Lil Slam2"
    ${LIL_SLAM2_ICON_ARGS}
    NEEDS_WEB_BROWSER TRUE
    ${LIL_SLAM2_WEBVIEW2_ARGS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
  )

  juce_add_binary_data(PureArtwork
    SOURCES
      Assets/lil_slam2_ui.html
      Assets/slime_studios_intro.webp
      Assets/lil_slam2_chassis.webp
      Assets/crackles_v4.webp
      Assets/logo_cohesive_hi.webp
      Assets/logo_mask.webp
      Assets/cavity_tubes_hi.webp
      Assets/cavity_res_hi.webp
      Assets/cavity_velvet_bounce.webp
      Assets/pipes_glow.webp
      Assets/pipes_mask.webp
      Assets/slime_00.webp
      Assets/slime_01.webp
      Assets/slime_02.webp
      Assets/slime_03.webp
      Assets/slime_04.webp
      Assets/slime_05.webp
      Assets/slime_06.webp
      Assets/slime_07.webp
      Assets/slime_08.webp
      Assets/slime_09.webp
      Assets/slime_10.webp
      Assets/slime_11.webp
      Assets/slime_12.webp
      Assets/slime_13.webp
      Assets/slime_14.webp
      Assets/slime_15.webp
      Assets/slime_16.webp
      Assets/slime_17.webp
      Assets/slime_18.webp
      Assets/slime_19.webp
      Assets/slime_20.webp
      Assets/slime_21.webp
      Assets/slime_22.webp
      Assets/slime_23.webp
      Assets/slime_24.webp
      Assets/slime_25.webp
      Assets/slime_26.webp
      Assets/slime_27.webp
      Assets/slime_28.webp
      Assets/slime_29.webp
      Assets/slime_30.webp
      Assets/slime_31.webp
      Assets/slime_32.webp
      Assets/slime_33.webp
      Assets/slime_34.webp
      Assets/slime_35.webp
      Assets/slime_36.webp
      Assets/slime_37.webp
      Assets/slime_38.webp
      Assets/slime_39.webp
      Assets/slime_40.webp
      Assets/slime_41.webp
      Assets/slime_42.webp
      Assets/slime_43.webp
      Assets/pipes_00.webp
      Assets/pipes_01.webp
      Assets/pipes_02.webp
      Assets/pipes_03.webp
      Assets/pipes_04.webp
      Assets/pipes_05.webp
      Assets/pipes_06.webp
      Assets/pipes_07.webp
  )

  # Use the official optimized processor; preserve the original plug-in identity.
  file(READ "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin.cpp" LIL_SLAM2_PROCESSOR)
  string(REPLACE [[return "CHUGZILLA Winter Rampage";]] [[return "Lil Slam2";]]
    LIL_SLAM2_PROCESSOR "${LIL_SLAM2_PROCESSOR}")
  file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/generated")
  file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/Plugin.cpp"
    CONTENT "#include <juce_gui_extra/juce_gui_extra.h>\n${LIL_SLAM2_PROCESSOR}" @ONLY)
  target_sources(LilSlam2App PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/Plugin.cpp")
  target_include_directories(LilSlam2App PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Plugin.cpp")

  target_compile_definitions(LilSlam2App
    PRIVATE
      JUCE_WEB_BROWSER=1
      JUCE_USE_CURL=0
      JUCE_VST3_CAN_REPLACE_VST2=0
      $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2=1>
      $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>
  )

  # Preserve predictable floating-point behavior; never use fast-math.
  if(MSVC)
    target_compile_options(LilSlam2App PRIVATE /fp:strict)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(LilSlam2App PRIVATE -ffp-contract=off -fno-fast-math)
  endif()
  if(LILSLAM_PERF_EXACT)
    target_compile_definitions(LilSlam2App PRIVATE LILSLAM_PERF_EXACT=1)
  endif()
  target_link_libraries(LilSlam2App
    PRIVATE
      PureArtwork
      juce::juce_audio_utils
      juce::juce_gui_extra
      juce::juce_dsp
    PUBLIC
      juce::juce_recommended_config_flags
      juce::juce_recommended_lto_flags
  )
endif()

add_executable(performance_combined Tests/PerformanceTests.cpp)
add_executable(performance_exact Tests/PerformanceTests.cpp)
add_test(NAME performance_combined COMMAND performance_combined)
add_test(NAME performance_exact COMMAND performance_exact)
foreach(target IN ITEMS performance_combined performance_exact)
  target_include_directories(${target} PRIVATE Source)
  if(MSVC)
    target_compile_options(${target} PRIVATE /fp:strict)
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(${target} PRIVATE -ffp-contract=off -fno-fast-math)
  endif()
endforeach()
target_compile_definitions(performance_exact PRIVATE LILSLAM_PERF_EXACT=1)

add_executable(release_defaults_tests Tests/ReleaseDefaultsTests.cpp)
target_include_directories(release_defaults_tests PRIVATE Source)
if(MSVC)
  target_compile_options(release_defaults_tests PRIVATE /fp:strict)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(release_defaults_tests PRIVATE -ffp-contract=off -fno-fast-math)
endif()
add_test(NAME release_defaults COMMAND release_defaults_tests)
