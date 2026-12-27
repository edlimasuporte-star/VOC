cmake_minimum_required(VERSION 3.22)

# Universal Binary (Apple Silicon + Intel) por padrao no macOS
if(APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(VOC VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

option(VOC_BUILD_TESTS "Build DSP unit tests" ON)

# ---------------------------------------------------------------- JUCE 8
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ---------------------------------------------------------------- Plugin
set(VOC_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND VOC_FORMATS AU)
endif()

juce_add_plugin(VOC
    COMPANY_NAME                "THEEDLIMA"
    COMPANY_WEBSITE             "https://github.com/edlimasuporte-star/VOC"
    BUNDLE_ID                   "com.theedlima.voc"
    PLUGIN_MANUFACTURER_CODE    Thed
    PLUGIN_CODE                 Voc1
    PRODUCT_NAME                "VOC"
    VERSION                     ${PROJECT_VERSION}
    FORMATS                     ${VOC_FORMATS}
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Pitch\ Shift
    AU_MAIN_TYPE                kAudioUnitType_MusicEffect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "VOC needs microphone access to process your voice in Standalone mode."
    COPY_PLUGIN_AFTER_BUILD     FALSE
)

juce_generate_juce_header(VOC)

# macOS (builds fora do Xcode): o JUCE gera o moduleinfo.json do VST3 depois de assinar o pacote,
# o que invalida a assinatura e faz o Ableton recusar o plugin. Re-assina (ad-hoc) ao final.
if(APPLE AND NOT CMAKE_GENERATOR STREQUAL "Xcode")
    foreach(fmt IN ITEMS VST3 AU Standalone)
        if(TARGET VOC_${fmt})
            add_custom_command(TARGET VOC_${fmt} POST_BUILD
                COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:VOC_${fmt}>"
                COMMENT "Re-signing VOC ${fmt} (ad-hoc)"
                VERBATIM)
        endif()
    endforeach()
endif()

file(GLOB VOC_FACTORY_PRESETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Source/presets/factory/*.xml)

# Arte, fontes e presets de fabrica embutidos (fontes DM Mono e Archivo Black: SIL Open Font License)
juce_add_binary_data(VOCAssets
    NAMESPACE VOCBinary
    HEADER_NAME VOCBinaryData.h
    SOURCES
        Resources/helmet.png
        Resources/space_background.jpg
        Resources/fonts/DMMono-Regular.ttf
        Resources/fonts/DMMono-Medium.ttf
        Resources/fonts/ArchivoBlack-Regular.ttf
        ${VOC_FACTORY_PRESETS}
)
set_target_properties(VOCAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(VOC PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Parameters.cpp
    Source/dsp/PitchDetector.cpp
    Source/dsp/PsolaAnalyzer.cpp
    Source/dsp/PsolaVoice.cpp
    Source/dsp/HarmonyEngine.cpp
    Source/dsp/CarrierSynth.cpp
    Source/dsp/Vocoder.cpp
    Source/dsp/FxRack.cpp
    Source/dsp/Orbit.cpp
    Source/dsp/Eq.cpp
    Source/dsp/PitchCorrector.cpp
    Source/presets/PresetManager.cpp
    Source/presets/MindEngine.cpp
    Source/ui/VintageTheme.cpp
    Source/ui/VintageControls.cpp
    Source/ui/HelmetVisualizer.cpp
    Source/ui/EditDrawer.cpp
    Source/ui/EqGraph.cpp
    Source/ui/MindPanel.cpp
)

target_include_directories(VOC PRIVATE Source)

target_compile_definitions(VOC PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(VOC
    PRIVATE
        VOCAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ---------------------------------------------------------------- Testes
if(VOC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
