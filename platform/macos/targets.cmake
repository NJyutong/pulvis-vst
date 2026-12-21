# Loaded by the root project after the Csound scores and VST SDK are configured.
if(NOT XCODE)
  message(FATAL_ERROR "Use the Xcode generator for macOS")
endif()
set(AUDIOUNIT_ROOT "${CMAKE_SOURCE_DIR}/deps/AudioUnitSDK" CACHE PATH "Apple AudioUnitSDK 1.3.0")
set(mac "${CMAKE_CURRENT_LIST_DIR}")
set(wrapper "${public_sdk_SOURCE_DIR}/source/vst/auwrapper")
if(NOT EXISTS "${CSOUND_ROOT}/Headers/csound.h" OR NOT EXISTS "${AUDIOUNIT_ROOT}/include/AudioUnitSDK/AUBase.h")
  message(FATAL_ERROR "Check CSOUND_ROOT and AUDIOUNIT_ROOT in the macOS workflow")
endif()

# Use Apple's library sources and Steinberg's wrapper. The SDK's example AU
# installation step writes into ~/Library. Staging here is entirely local.
file(GLOB apple_sources CONFIGURE_DEPENDS "${AUDIOUNIT_ROOT}/src/AudioUnitSDK/*.cpp")
add_library(PulvisAudioUnitSDK STATIC ${apple_sources})
target_include_directories(PulvisAudioUnitSDK PUBLIC "${AUDIOUNIT_ROOT}/include")
target_compile_features(PulvisAudioUnitSDK PUBLIC cxx_std_20)
set_target_properties(PulvisAudioUnitSDK PROPERTIES CXX_VISIBILITY_PRESET hidden)

function(pulvis_mac target product variant type subtype)
  if(type STREQUAL "aufx")
    set(input1 1)
    set(input2 2)
    set(sources src/plugin.cpp src/engine.cpp src/freeze_view.cpp)
  else()
    set(input1 0)
    set(input2 0)
    set(sources src/instrument.cpp src/instrument_engine.cpp src/fixed_read.cpp)
  endif()
  set(identifier "io.github.njyutong.pulvis.${subtype}")
  smtg_add_vst3plugin(${target} PACKAGE_NAME "${product}" ${sources} "${mac}/editor.mm" "${mac}/native_canvas.mm")
  target_link_libraries(${target} PRIVATE sdk pulvis_license "-framework Cocoa" "-framework CoreFoundation"
    "-framework CoreGraphics" "-framework UniformTypeIdentifiers")
  target_include_directories(${target} PRIVATE src "${mac}" "${CSOUND_ROOT}/Headers")
  target_compile_definitions(${target} PRIVATE ${variant} PULVIS_PANEL=${target}Panel)
  target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
  smtg_target_set_bundle(${target} BUNDLE_IDENTIFIER "${identifier}.vst3"
    INFOPLIST "${mac}/vst3.plist" EXTENSION vst3)

  set(au "${target}AU")
  add_library(${au} MODULE "${wrapper}/aucocoaview.mm" "${wrapper}/auwrapper.mm" "${wrapper}/NSDataIBStream.mm")
  # AUUtility.h exposes std::span and concepts to the Objective-C++ wrapper.
  set_target_properties(${au} PROPERTIES OBJCXX_STANDARD 20 OBJCXX_STANDARD_REQUIRED YES
    XCODE_ATTRIBUTE_CLANG_CXX_LANGUAGE_STANDARD "c++20")
  target_compile_definitions(${au} PRIVATE SMTG_AUWRAPPER_USES_AUSDK CA_USE_AUDIO_PLUGIN_ONLY=0
    SMTG_AUCocoaUIBase_CLASS_NAME=${target}CocoaUI)
  target_compile_options(${au} PRIVATE -fno-objc-arc)
  target_link_libraries(${au} PRIVATE sdk_hosting PulvisAudioUnitSDK
    "-framework AudioUnit" "-framework CoreMIDI" "-framework AudioToolbox"
    "-framework CoreFoundation" "-framework Carbon" "-framework Cocoa" "-framework CoreAudio")
  configure_file("${mac}/au.plist.in" "${CMAKE_BINARY_DIR}/${au}.plist" @ONLY)
  smtg_target_set_bundle(${au} BUNDLE_IDENTIFIER "${identifier}.au"
    INFOPLIST "${CMAKE_BINARY_DIR}/${au}.plist" EXTENSION component)
  set_target_properties(${au} PROPERTIES OUTPUT_NAME "${product}" BUNDLE_EXTENSION component
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/AU")
  set_target_properties(${target} PROPERTIES BUNDLE_EXTENSION vst3)
  set_target_properties(${target} ${au} PROPERTIES PREFIX "" XCODE_ATTRIBUTE_PRODUCT_NAME "${product}"
    XCODE_ATTRIBUTE_CODE_SIGNING_ALLOWED NO XCODE_ATTRIBUTE_ONLY_ACTIVE_ARCH NO)
  add_dependencies(${au} ${target})
  add_dependencies(pulvis_mac_all ${au})
  foreach(bundle IN ITEMS ${target} ${au})
    file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/paths/$<CONFIG>/${bundle}"
         CONTENT "$<TARGET_BUNDLE_DIR:${bundle}>\n")
  endforeach()
endfunction()

add_custom_target(pulvis_mac_all)
add_dependencies(pulvis_mac_all validator)
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/paths/$<CONFIG>/validator" CONTENT "$<TARGET_FILE:validator>\n")
pulvis_mac(PulvisFreezeFX "Pulvis Freeze FX" PULVIS_FREEZE_PLUGIN aufx PlFz)
pulvis_mac(PulvisGrainOsc "Pulvis Grain Osc" PULVIS_GRAIN_OSC_PLUGIN aumu PlOs)
pulvis_mac(PulvisGrainSample "Pulvis Grain Sample" PULVIS_GRAIN_SAMPLE_PLUGIN aumu PlSm)

# Exercise AppKit on the installed module. Never include the host in the package.
add_executable(pulvis_mac_editor_test EXCLUDE_FROM_ALL tests/mac-editor.mm
  "${public_sdk_SOURCE_DIR}/source/vst/hosting/module_mac.mm"
  "${public_sdk_SOURCE_DIR}/source/vst/hosting/plugprovider.cpp")
# Match Steinberg's validator target: module_mac.mm has an ARC compile-time guard.
set_source_files_properties(
  "${public_sdk_SOURCE_DIR}/source/vst/hosting/module_mac.mm" PROPERTIES
  COMPILE_FLAGS "-fobjc-arc")
target_compile_options(pulvis_mac_editor_test PRIVATE "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(pulvis_mac_editor_test PRIVATE sdk_hosting "-framework Cocoa" "-framework CoreFoundation"
  "-framework AudioToolbox" "-framework AudioUnit")
add_dependencies(pulvis_mac_all pulvis_mac_editor_test)
file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/paths/$<CONFIG>/editor-test" CONTENT "$<TARGET_FILE:pulvis_mac_editor_test>\n")
