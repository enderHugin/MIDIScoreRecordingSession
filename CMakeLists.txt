# CMakeLists.txt
cmake_minimum_required(VERSION 3.22)

# La versión sale del archivo VERSION (la usan también el instalador y la página de descarga)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" MIDISCORERECSESSION_VERSION)
string(STRIP "${MIDISCORERECSESSION_VERSION}" MIDISCORERECSESSION_VERSION)
# Si cambia VERSION, se vuelve a configurar (si no, el programa seguiría diciendo la versión vieja)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
project(MIDIScoreRecordingSession VERSION ${MIDISCORERECSESSION_VERSION} LANGUAGES C CXX)

# En Windows, la librería de Visual C++ va dentro del .exe: no hace falta instalar nada más
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: se descarga automáticamente, o se usa una copia local con -DJUCE_DIR=ruta
set(JUCE_DIR "" CACHE PATH "Ruta a una copia local de JUCE (opcional)")
# (con los arreglos de tools/patch_juce.cmake)
if(JUCE_DIR)
    execute_process(COMMAND ${CMAKE_COMMAND} -DJUCE_SRC=${JUCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/patch_juce.cmake
                    COMMAND_ERROR_IS_FATAL ANY)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE
        PATCH_COMMAND ${CMAKE_COMMAND} -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/patch_juce.cmake)
    FetchContent_MakeAvailable(JUCE)
endif()

# Shine: codificador MP3 (LGPL) para «Exportar audio» en MP3. Se descarga, o -DSHINE_DIR=ruta
set(SHINE_DIR "" CACHE PATH "Ruta a una copia local de shine 3.1.1 (opcional)")
if(NOT SHINE_DIR)
    include(FetchContent)
    FetchContent_Declare(shine
        GIT_REPOSITORY https://github.com/toots/shine.git
        GIT_TAG 3.1.1
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(shine)
    set(SHINE_DIR ${shine_SOURCE_DIR})
endif()
add_library(shine STATIC
    ${SHINE_DIR}/src/lib/bitstream.c ${SHINE_DIR}/src/lib/huffman.c ${SHINE_DIR}/src/lib/l3bitstream.c
    ${SHINE_DIR}/src/lib/l3loop.c ${SHINE_DIR}/src/lib/l3mdct.c ${SHINE_DIR}/src/lib/l3subband.c
    ${SHINE_DIR}/src/lib/layer3.c ${SHINE_DIR}/src/lib/reservoir.c ${SHINE_DIR}/src/lib/tables.c)
target_include_directories(shine PUBLIC ${SHINE_DIR}/src/lib)
if(MSVC)
    # /D no admite macros con parámetros: se fuerza un encabezado que anula __attribute__ de GCC
    file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/shine_msvc.h "#define __attribute__(x)\n")
    target_compile_definitions(shine PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(shine PRIVATE /w /FI${CMAKE_CURRENT_BINARY_DIR}/shine_msvc.h)
else()
    target_compile_options(shine PRIVATE -w)
endif()
set_target_properties(shine PROPERTIES POSITION_INDEPENDENT_CODE ON)

include(FetchContent)
# WebRTC (libdatachannel): el directo, como pantalla y sonido compartidos de aparato a aparato.
# Con Mbed TLS dentro del programa (sin OpenSSL ni DLL aparte). Solo canales de datos.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
set(DISABLE_PACKAGE_CONFIG_AND_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(mbedtls
    GIT_REPOSITORY https://github.com/Mbed-TLS/mbedtls.git
    GIT_TAG v3.6.8
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(mbedtls)
target_compile_definitions(mbedcrypto PUBLIC MBEDTLS_SSL_DTLS_SRTP)
foreach(t mbedtls mbedx509 mbedcrypto)
    set_target_properties(${t} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endforeach()
add_library(MbedTLS::MbedTLS ALIAS mbedtls)
add_library(MbedTLS::MbedCrypto ALIAS mbedcrypto)
add_library(MbedTLS::MbedX509 ALIAS mbedx509)
set(USE_MBEDTLS ON CACHE BOOL "" FORCE)
set(NO_MEDIA ON CACHE BOOL "" FORCE)
set(NO_WEBSOCKET ON CACHE BOOL "" FORCE)
set(NO_EXAMPLES ON CACHE BOOL "" FORCE)
set(NO_TESTS ON CACHE BOOL "" FORCE)
FetchContent_Declare(libdatachannel
    GIT_REPOSITORY https://github.com/paullouisageneau/libdatachannel.git
    GIT_TAG v0.23.2
    GIT_SHALLOW TRUE
    GIT_SUBMODULES deps/plog deps/usrsctp deps/libjuice deps/json)
# Su biblioteca compartida (que no se usa: se enlaza la estática) solo existe para que sus reglas
# de instalación no fallen en Visual Studio; no se compila
set(BUILD_SHARED_LIBS ON)
FetchContent_MakeAvailable(libdatachannel)
unset(BUILD_SHARED_LIBS)
set_target_properties(datachannel PROPERTIES EXCLUDE_FROM_ALL ON)

# La fuente musical; las texturas de copos de nieve y los fondos de fábrica (los mismos en web/CMakeLists.txt)
juce_add_binary_data(MIDIScoreRecordingSessionData SOURCES resources/fonts/Bravura.otf
    resources/texturas/copos_muchos.png resources/texturas/copos_estampado.png resources/texturas/copos_sueltos.png
    resources/texturas/copos_piezas.png
    resources/fondos/navidad_luna.jpg resources/fondos/navidad_aurora.jpg)

juce_add_gui_app(MIDIScoreRecordingSession
    PRODUCT_NAME "MIDIScoreRecordingSession"
    COMPANY_NAME "enderHugin"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/resources/icon_small.png"   # 16 y 32 px: la misma hoja, simplificada
    VERSION ${PROJECT_VERSION})

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
target_sources(MIDIScoreRecordingSession PRIVATE ${APP_SOURCES})

# Linux: HTTPS (GitHub, Social, buscar actualizaciones) con libcurl. Sin él, JUCE solo sabe hablar
# http:// y todo lo de internet fallaba («No hay conexión con GitHub»). Se busca al usarlo (la
# libcurl que tenga el sistema: la de GnuTLS o la de OpenSSL), así que el programa no depende de
# ella para instalarse ni para abrirse sin conexión. (En Windows y macOS no se usa.)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(MSRS_CURL JUCE_USE_CURL=1 JUCE_LOAD_CURL_SYMBOLS_LAZILY=1)
else()
    set(MSRS_CURL JUCE_USE_CURL=0)
endif()

set(MIDISCORERECSESSION_DEFINITIONS
    JUCE_WEB_BROWSER=0
    ${MSRS_CURL}
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_APPLICATION_NAME_STRING="MIDI Score Recording Session"
    JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")

target_compile_definitions(MIDIScoreRecordingSession PRIVATE ${MIDISCORERECSESSION_DEFINITIONS})
# Los textos del código están en UTF-8 (acentos y eñes)
target_compile_options(MIDIScoreRecordingSession PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

set(MIDISCORERECSESSION_LIBS
    MIDIScoreRecordingSessionData
    shine
    juce::juce_audio_utils
    juce::juce_cryptography
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

# (Mbed TLS también para hablar con el Chromecast directamente, sin navegador)
target_link_libraries(MIDIScoreRecordingSession PRIVATE ${MIDISCORERECSESSION_LIBS} LibDataChannel::LibDataChannelStatic mbedtls mbedx509 mbedcrypto juce::juce_recommended_lto_flags)

# Herramienta de prueba: dibuja una partitura en un PNG sin abrir ventanas.
option(MIDISCORERECSESSION_BUILD_TOOLS "Compilar herramientas de prueba" OFF)
if(MIDISCORERECSESSION_BUILD_TOOLS)
    juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
    file(GLOB TOOL_SOURCES src/model/*.cpp src/ui/ScoreCanvas.cpp src/ui/PianoRoll.cpp src/ui/MusicFont.cpp src/ui/Shortcuts.cpp src/ui/Theme.cpp src/ui/Style.cpp src/ui/WindowOwner.cpp src/audio/SynthPatch.cpp src/audio/StreamAudio.cpp src/util/AppLog.cpp src/audio/BasicSynth.cpp src/audio/GmMap.cpp src/audio/SoundFontStore.cpp src/audio/AudioExport.cpp src/audio/RenderedPlayback.cpp src/audio/RenderStream.cpp src/ui/SynthEditor.cpp src/audio/Dx7Voice.cpp src/audio/Dx7Engine.cpp src/audio/Dx7Synth.cpp src/ui/Dx7Editor.cpp src/audio/AdditivePatch.cpp src/audio/AdditiveEngine.cpp src/audio/AdditiveSynth.cpp src/audio/AdditiveFactoryData.cpp src/ui/AdditiveEditor.cpp src/audio/SampleInstrument.cpp src/audio/Sampler.cpp src/ui/SampleEditor.cpp src/ui/ScorePrint.cpp src/ui/PdfGraphics.cpp src/ui/UnsureOptions.cpp src/ui/IconSets.cpp src/ui/IconSetsData.cpp src/transcribe/Transkun.cpp src/transcribe/OnnxBackendNative.cpp src/transcribe/PianoArrange.cpp src/transcribe/TempoFit.cpp src/audio/SoundFromRecording.cpp src/net/CastServer.cpp)
    target_compile_options(RenderTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_sources(RenderTest PRIVATE tools/RenderTest.cpp ${TOOL_SOURCES})
    target_include_directories(RenderTest PRIVATE src)
    target_compile_definitions(RenderTest PRIVATE ${MIDISCORERECSESSION_DEFINITIONS})
    target_link_libraries(RenderTest PRIVATE ${MIDISCORERECSESSION_LIBS})

    # Prueba del motor de audio sin aparato de sonido (lo que llega del teclado, ¿suena?)
    juce_add_console_app(EngineTest PRODUCT_NAME "EngineTest")
    target_compile_options(EngineTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_sources(EngineTest PRIVATE tools/EngineTest.cpp src/audio/AudioEngine.cpp src/audio/MidiKeyboards.cpp src/audio/MidiWatch.cpp src/audio/PluginManager.cpp src/ui/WebRequest.cpp ${TOOL_SOURCES})
    target_include_directories(EngineTest PRIVATE src)
    target_compile_definitions(EngineTest PRIVATE ${MIDISCORERECSESSION_DEFINITIONS})
    target_compile_definitions(EngineTest PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1) # (para dejar pasar los temporizadores a ratos)
    target_link_libraries(EngineTest PRIVATE ${MIDISCORERECSESSION_LIBS})

    # El instrumento aditivo, solo su motor: sus comprobaciones y tocar un banco a un WAV (para compararlo con lo medido)
    juce_add_console_app(AditivoTest PRODUCT_NAME "AditivoTest")
    target_compile_options(AditivoTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
    target_sources(AditivoTest PRIVATE tools/AditivoTest.cpp src/audio/AdditivePatch.cpp src/audio/AdditiveEngine.cpp)
    target_include_directories(AditivoTest PRIVATE src)
    target_compile_definitions(AditivoTest PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(AditivoTest PRIVATE juce::juce_audio_formats juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
