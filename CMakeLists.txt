# CMakeLists.txt
cmake_minimum_required(VERSION 3.22)

# La versión sale del archivo VERSION (la usan también el instalador y la página de descarga)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" SCORERECSESSION_VERSION)
string(STRIP "${SCORERECSESSION_VERSION}" SCORERECSESSION_VERSION)
project(ScoreRecordingSession VERSION ${SCORERECSESSION_VERSION} LANGUAGES C CXX)

# En Windows, la librería de Visual C++ va dentro del .exe: no hace falta instalar nada más
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: se descarga automáticamente, o se usa una copia local con -DJUCE_DIR=ruta
set(JUCE_DIR "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(ScoreRecordingSessionData SOURCES resources/fonts/Bravura.otf)

juce_add_gui_app(ScoreRecordingSession
    PRODUCT_NAME "ScoreRecordingSession"
    COMPANY_NAME "enderHugin"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png"
    VERSION ${PROJECT_VERSION})

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
target_sources(ScoreRecordingSession PRIVATE ${APP_SOURCES})

set(SCORERECSESSION_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_APPLICATION_NAME_STRING="Score Recording Session"
    JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")

target_compile_definitions(ScoreRecordingSession PRIVATE ${SCORERECSESSION_DEFINITIONS})
# Los textos del código están en UTF-8 (acentos y eñes)
target_compile_options(ScoreRecordingSession PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(SCORERECSESSION_LIBS
    ScoreRecordingSessionData
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

target_link_libraries(ScoreRecordingSession PRIVATE ${SCORERECSESSION_LIBS} juce::juce_recommended_lto_flags)

# Herramienta de prueba: dibuja una partitura en un PNG sin abrir ventanas.
option(SCORERECSESSION_BUILD_TOOLS "Compilar herramientas de prueba" OFF)
if(SCORERECSESSION_BUILD_TOOLS)
    juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
    file(GLOB TOOL_SOURCES src/model/*.cpp src/ui/ScoreCanvas.cpp src/ui/MusicFont.cpp)
    target_sources(RenderTest PRIVATE tools/RenderTest.cpp ${TOOL_SOURCES})
    target_include_directories(RenderTest PRIVATE src)
    target_compile_definitions(RenderTest PRIVATE ${SCORERECSESSION_DEFINITIONS})
    target_link_libraries(RenderTest PRIVATE ${SCORERECSESSION_LIBS})
endif()
