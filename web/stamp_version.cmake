# stamp_version.cmake
# Copia index.html poniendo la versión en las direcciones de los scripts (?v=...), para que el
# navegador no mezcle archivos de una versión con los de otra que tenga en caché.
file(READ "${IN}" content)
string(REPLACE "__WEBVERSION__" "${VERSION}" content "${content}")
file(WRITE "${OUT}" "${content}")
