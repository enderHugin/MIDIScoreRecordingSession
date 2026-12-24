# CMakeLists.txt
# Versión web: la misma aplicación compilada a WebAssembly con Emscripten.
#   emcmake cmake -S web -B build-web -DJUCE_DIR=ruta/a/JUCE-parcheado && cmake --build build-web
# JUCE se parchea con web/juce/ (capa de navegador: ventanas en canvas, fuentes, audio, Web MIDI).
cmake_minimum_required(VERSION 3.22)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/../VERSION APP_VERSION LIMIT_COUNT 1)
project(MIDIScoreRecordingSessionWeb VERSION ${APP_VERSION} LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

set(JUCE_DIR "" CACHE PATH "JUCE 8.0.4 ya parcheado para la web")
set(SHINE_DIR "" CACHE PATH "shine 3.1.1")
add_subdirectory(${JUCE_DIR} JUCE)

add_library(shine STATIC
    ${SHINE_DIR}/src/lib/bitstream.c ${SHINE_DIR}/src/lib/huffman.c ${SHINE_DIR}/src/lib/l3bitstream.c
    ${SHINE_DIR}/src/lib/l3loop.c ${SHINE_DIR}/src/lib/l3mdct.c ${SHINE_DIR}/src/lib/l3subband.c
    ${SHINE_DIR}/src/lib/layer3.c ${SHINE_DIR}/src/lib/reservoir.c ${SHINE_DIR}/src/lib/tables.c)
target_include_directories(shine PUBLIC ${SHINE_DIR}/src/lib)
target_compile_options(shine PRIVATE -w -pthread -fwasm-exceptions)

# BinaryData (la fuente musical, las texturas de copos y los fondos) sin juceaide: los mismos recursos
# y nombres que en ../CMakeLists.txt
set(BD ${CMAKE_CURRENT_BINARY_DIR}/BinaryData)
file(MAKE_DIRECTORY ${BD})
set(BD_FILES ${ROOT}/resources/fonts/Bravura.otf
             ${ROOT}/resources/texturas/copos_muchos.png ${ROOT}/resources/texturas/copos_estampado.png ${ROOT}/resources/texturas/copos_sueltos.png
             ${ROOT}/resources/texturas/copos_piezas.png
             ${ROOT}/resources/fondos/navidad_luna.jpg ${ROOT}/resources/fondos/navidad_aurora.jpg)
set(BD_NAMES Bravura_otf copos_muchos_png copos_estampado_png copos_sueltos_png copos_piezas_png navidad_luna_jpg navidad_aurora_jpg)
string(REPLACE ";" "," BD_FILES_ARG "${BD_FILES}")
string(REPLACE ";" "," BD_NAMES_ARG "${BD_NAMES}")
add_custom_command(OUTPUT ${BD}/BinaryData.cpp ${BD}/BinaryData.h
    COMMAND ${CMAKE_COMMAND} -DIN=${BD_FILES_ARG} -DNAME=${BD_NAMES_ARG} -DOUT=${BD} -P ${CMAKE_CURRENT_SOURCE_DIR}/binarydata.cmake
    DEPENDS ${BD_FILES} ${CMAKE_CURRENT_SOURCE_DIR}/binarydata.cmake
    VERBATIM)

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS ${ROOT}/src/*.cpp)
add_executable(MIDIScoreRecordingSession ${APP_SOURCES} ${BD}/BinaryData.cpp)
target_include_directories(MIDIScoreRecordingSession PRIVATE ${BD} ${ROOT}/src)
target_compile_definitions(MIDIScoreRecordingSession PRIVATE
    JUCE_STANDALONE_APPLICATION=1
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=0 JUCE_USE_FONTCONFIG=0 JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_LITTLE_ENDIAN=1  # JUCE no lo pone para WebAssembly: sin esto, los MIDI y WAV se escribían (y los WAV se leían) al revés
    JUCE_APPLICATION_NAME_STRING="MIDI Score Recording Session"
    JUCE_APPLICATION_VERSION_STRING="${APP_VERSION}"
    SCORESESSION_WEB=1)
target_compile_options(MIDIScoreRecordingSession PRIVATE -pthread -sUSE_FREETYPE=1 -fwasm-exceptions)
target_link_libraries(MIDIScoreRecordingSession PRIVATE shine
    juce::juce_audio_utils juce::juce_cryptography juce::juce_audio_processors juce::juce_dsp juce::juce_gui_extra)
set_target_properties(MIDIScoreRecordingSession PROPERTIES SUFFIX ".js")
option(WEB_PROFILING "Nombres de funciones en los errores" OFF)
if(WEB_PROFILING)
    target_link_options(MIDIScoreRecordingSession PRIVATE --profiling-funcs -sASSERTIONS=1)
endif()
target_link_options(MIDIScoreRecordingSession PRIVATE
    # Excepciones de WebAssembly (Safari 15.2, Chrome 95; la memoria compartida ya pide lo mismo): con las
    # antiguas (-fexceptions), miles de llamadas daban un rodeo por JavaScript en cada dibujo
    -pthread -sUSE_FREETYPE=1 -fwasm-exceptions
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=33554432 -sMAXIMUM_MEMORY=1073741824 -sSTACK_SIZE=1048576
    -sPTHREAD_POOL_SIZE=8 -sEXPORTED_FUNCTIONS=_main,_malloc,_free -sEXPORTED_RUNTIME_METHODS=ccall,cwrap,FS,ENV,addRunDependency,removeRunDependency,stringToNewUTF8,UTF8ToString
    -sMODULARIZE=0 -sEXIT_RUNTIME=0 -lidbfs.js -Wl,--error-limit=0
    --embed-file ${CMAKE_CURRENT_SOURCE_DIR}/fonts@/usr/share/fonts)

# La página: el HTML, el lado JavaScript de JUCE y el icono, junto al .js/.wasm
set(SHELL_FILES juce-web.js juce-web.css coi-serviceworker.js manifest.json)
add_custom_command(TARGET MIDIScoreRecordingSession POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DIN=${CMAKE_CURRENT_SOURCE_DIR}/shell/index.html -DOUT=$<TARGET_FILE_DIR:MIDIScoreRecordingSession>/index.html
            -DVERSION=${APP_VERSION} -DWASM=$<TARGET_FILE_DIR:MIDIScoreRecordingSession>/MIDIScoreRecordingSession.wasm
            -DJS=$<TARGET_FILE_DIR:MIDIScoreRecordingSession>/MIDIScoreRecordingSession.js
            "-DEXTRA=${CMAKE_CURRENT_SOURCE_DIR}/shell/juce-web.js\;${CMAKE_CURRENT_SOURCE_DIR}/shell/juce-web.css\;$<TARGET_FILE_DIR:MIDIScoreRecordingSession>/MIDIScoreRecordingSession.worker.js"
            -P ${CMAKE_CURRENT_SOURCE_DIR}/stamp_version.cmake)
foreach(f ${SHELL_FILES})
    add_custom_command(TARGET MIDIScoreRecordingSession POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_CURRENT_SOURCE_DIR}/shell/${f} $<TARGET_FILE_DIR:MIDIScoreRecordingSession>/${f})
endforeach()
# Las fuentes también sueltas: el navegador dibuja las letras con ellas si no hay Arial
add_custom_command(TARGET MIDIScoreRecordingSession POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/fonts $<TARGET_FILE_DIR:MIDIScoreRecordingSession>/fonts)
add_custom_command(TARGET MIDIScoreRecordingSession POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy ${ROOT}/resources/icon.png $<TARGET_FILE_DIR:MIDIScoreRecordingSession>/icon.png)
