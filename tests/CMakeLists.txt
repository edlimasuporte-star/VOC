add_executable(VOCTests
    main.cpp
    ProcessorTests.cpp
    PitchTests.cpp
    HarmonyTests.cpp
    VocoderTests.cpp
    FxModTests.cpp
    EditorTests.cpp
    PresetTests.cpp
    ReleaseTests.cpp
    OrbitTests.cpp
    EqTests.cpp
)

target_compile_features(VOCTests PRIVATE cxx_std_20)
target_include_directories(VOCTests PRIVATE ${CMAKE_SOURCE_DIR}/Source)

# Linka com o codigo compartilhado do plugin (alvo "VOC" gerado pelo JUCE).
target_link_libraries(VOCTests PRIVATE
    VOC
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
)

target_compile_definitions(VOCTests PRIVATE JUCE_UNIT_TESTS=1)

add_test(NAME VOCTests COMMAND VOCTests)
