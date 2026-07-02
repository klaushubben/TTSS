cmake_minimum_required(VERSION 3.24)

# Read version from version.txt
file(READ "${CMAKE_SOURCE_DIR}/version.txt" TTSS2_VERSION)
string(STRIP "${TTSS2_VERSION}" TTSS2_VERSION)

project(TTSS2 VERSION ${TTSS2_VERSION})

set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS deployment version")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures for macOS")
option(TTSS2_BUILD_INSTALLER "Build and sign the AU installer package after plugin build" ON)

# Auto-version: bump patch on source changes, generate Version.h
add_custom_target(AutoVersion ALL
    COMMAND ${CMAKE_COMMAND}
        -DTTSS2_SOURCE_DIR=${CMAKE_SOURCE_DIR}
        -DTTSS2_BINARY_DIR=${CMAKE_BINARY_DIR}
        -P ${CMAKE_SOURCE_DIR}/cmake/AutoVersion.cmake
    COMMENT "Checking version..."
)

add_subdirectory(JUCE)

juce_add_plugin(TTSS2
    COMPANY_NAME "TTSS"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PLUGIN_MANUFACTURER_CODE Ttss
    PLUGIN_CODE Tt8v
    FORMATS AU Standalone
    COPY_PLUGIN_AFTER_BUILD TRUE
    PRODUCT_NAME "TTSS2"
    BUNDLE_ID "com.ttss.ttss-8voice"
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
)

add_dependencies(TTSS2 AutoVersion)

target_sources(TTSS2
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/TTS/AVSpeechTTSEngine.mm
        Source/Audio/ClipRepository.cpp
        Source/Audio/VoicePool.cpp
        Source/UI/StepGridComponent.cpp
        Source/UI/TTSControlsComponent.cpp
        Source/UI/TimeSectionComponent.cpp
)

juce_add_binary_data(TTSS2_Assets
    SOURCES
        assets/bubblebackground.svg
        assets/bubblebackground_v2.svg
        assets/cloud_bubble.svg
        assets/oval_bubble.svg
        assets/Num1.svg
        assets/Num2.svg
        assets/Num3.svg
        assets/Num4.svg
        assets/SpeechBubble_carat.svg
        assets/TrackNumBG_fill.svg
        assets/TrackNumBG.svg
        assets/Next.svg
        assets/Next_grey.svg
        assets/Loop.svg
        assets/lilbubbles.svg
        assets/speakers-01.svg
        assets/speakers-02.svg
        assets/speakers-03.svg
        assets/speakers-04.svg
        assets/speakers-mute.svg
        assets/voiceBackground.svg
)

target_compile_features(TTSS2 PUBLIC cxx_std_17)

target_compile_definitions(TTSS2
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(TTSS2
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        TTSS2_Assets
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# Link macOS frameworks for AVSpeechSynthesizer
if(APPLE)
    target_link_libraries(TTSS2 PRIVATE "-framework AVFoundation")
endif()

# Obj-C++ compilation for .mm files
set_source_files_properties(Source/TTS/AVSpeechTTSEngine.mm PROPERTIES
    COMPILE_FLAGS "-x objective-c++"
)

if(APPLE AND TTSS2_BUILD_INSTALLER)
    set(CODESIGN_IDENTITY "Nick Hubben" CACHE STRING "Code signing identity")
    set(AU_COMPONENT "$<TARGET_BUNDLE_DIR:TTSS2_AU>")
    set(PKG_OUTPUT "${CMAKE_BINARY_DIR}/installer/TTSS2.pkg")

    add_custom_command(TARGET TTSS2_AU POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/installer"
        COMMAND codesign --force --sign "${CODESIGN_IDENTITY}" "${AU_COMPONENT}"
        COMMAND pkgbuild
            --component "${AU_COMPONENT}"
            --install-location /Library/Audio/Plug-Ins/Components
            --identifier com.ttss.ttss2
            --version "${TTSS2_VERSION}"
            ${PKG_OUTPUT}
        COMMENT "Signing AU and building installer package..."
    )
endif()
