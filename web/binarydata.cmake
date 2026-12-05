# binarydata.cmake
# Genera BinaryData.h/.cpp con un recurso (como juceaide), para compilar sin herramientas nativas.
file(READ ${IN} HEX HEX)
string(LENGTH "${HEX}" N)
math(EXPR SIZE "${N} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," BYTES "${HEX}")
file(WRITE ${OUT}/BinaryData.h "// BinaryData.h\n#pragma once\nnamespace BinaryData {\n extern const char* ${NAME};\n const int ${NAME}Size = ${SIZE};\n}\n")
file(WRITE ${OUT}/BinaryData.cpp "// BinaryData.cpp\n#include \"BinaryData.h\"\nstatic const unsigned char data_[] = {${BYTES}0};\nconst char* BinaryData::${NAME} = (const char*) data_;\n")
