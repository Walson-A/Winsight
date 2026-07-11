cmake_minimum_required(VERSION 3.22)

project(Winsight VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(WINSIGHT_USE_DEV_SERVER "Load the UI from the Vite dev server instead of the embedded bundle" OFF)

add_subdirectory(libs/JUCE)

juce_add_plugin(Winsight
    COMPANY_NAME "Walson"
    PRODUCT_NAME "Winsight"
    PLUGIN_MANUFACTURER_CODE Wals
    PLUGIN_CODE Wnsg
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Analyzer
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    NEEDS_WEBVIEW2 TRUE
    NEEDS_WEB_BROWSER TRUE
    # Déploiement auto dans le dossier VST3 par utilisateur (pas de droits
    # admin requis, scanné par FL Studio) : chaque build est testable direct.
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_COPY_DIR "$ENV{LOCALAPPDATA}/Programs/Common/VST3"
)

target_sources(Winsight PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/analysis/SampleAnalyzer.cpp
    src/analysis/KeyEstimator.cpp
    libs/minibpm/MiniBpm.cpp
)

target_include_directories(Winsight PRIVATE src libs/minibpm)

# Les sources contiennent des littéraux UTF-8 (textes français).
target_compile_options(Winsight PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# Code tiers : pas de warnings /W4 dessus.
set_source_files_properties(libs/minibpm/MiniBpm.cpp PROPERTIES COMPILE_OPTIONS "/w")

target_compile_definitions(Winsight PRIVATE
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

if(WINSIGHT_USE_DEV_SERVER)
    target_compile_definitions(Winsight PRIVATE WINSIGHT_DEV_SERVER_URL="http://localhost:5173/")
endif()

# L'UI buildée (ui/dist/ui.zip, produite par scripts/build-ui.ps1) est embarquée
# si présente ; sinon l'éditeur sert une page de secours (mode dev server).
set(WINSIGHT_UI_ZIP "${CMAKE_CURRENT_SOURCE_DIR}/ui/dist/ui.zip")
if(EXISTS "${WINSIGHT_UI_ZIP}")
    juce_add_binary_data(WinsightUiData SOURCES "${WINSIGHT_UI_ZIP}")
    target_link_libraries(Winsight PRIVATE WinsightUiData)
    target_compile_definitions(Winsight PRIVATE WINSIGHT_HAS_EMBEDDED_UI=1)
else()
    message(STATUS "Winsight: ui/dist/ui.zip absent — UI embarquée désactivée (page de secours).")
    target_compile_definitions(Winsight PRIVATE WINSIGHT_HAS_EMBEDDED_UI=0)
endif()

target_link_libraries(Winsight
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# ── CLI d'analyse (harnais de non-régression MIR, voir tests/) ──────────────
juce_add_console_app(WinsightAnalyzeCli PRODUCT_NAME "winsight-analyze")

target_sources(WinsightAnalyzeCli PRIVATE
    tools/analyze_cli/main.cpp
    src/analysis/SampleAnalyzer.cpp
    src/analysis/KeyEstimator.cpp
    libs/minibpm/MiniBpm.cpp
)

target_include_directories(WinsightAnalyzeCli PRIVATE src libs/minibpm)

target_compile_options(WinsightAnalyzeCli PRIVATE "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

target_compile_definitions(WinsightAnalyzeCli PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(WinsightAnalyzeCli
    PRIVATE
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
