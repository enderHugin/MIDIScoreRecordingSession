# stamp_version.cmake
# Copia index.html poniendo la versión en las direcciones de los scripts (?v=...), para que el
# navegador no mezcle archivos de una versión con los de otra que tenga en caché.
file(READ "${IN}" content)
string(REPLACE "__WEBVERSION__" "${VERSION}" content "${content}")
# El tamaño de la aplicación, para la barra de la primera descarga
set(bytes 12000000)
if(DEFINED WASM AND EXISTS "${WASM}")
    file(SIZE "${WASM}" bytes)
endif()
string(REPLACE "__WASMBYTES__" "${bytes}" content "${content}")
file(WRITE "${OUT}" "${content}")
