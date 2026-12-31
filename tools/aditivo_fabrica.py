# aditivo_fabrica.py
"""Mete los bancos aditivos de fábrica (resources/aditivo/*.aditivo) en el programa: escribe src/audio/AdditiveFactoryData.cpp
con el JSON de todos, comprimido. Se ejecuta a mano cuando cambia un banco:  python3 tools/aditivo_fabrica.py"""
import glob, gzip, json, os
raiz = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
bancos = []
for f in sorted(glob.glob(os.path.join(raiz, 'resources', 'aditivo', '*.aditivo'))):
    b = json.load(open(f, encoding='utf-8'))
    bancos.append({'nombre': b.get('nombre') or os.path.splitext(os.path.basename(f))[0], 'sonidos': b['sonidos']})
datos = gzip.compress(json.dumps({'bancos': bancos}, ensure_ascii=False, separators=(',', ':')).encode('utf-8'), 9, mtime=0)
lineas = []
for i in range(0, len(datos), 24):
    lineas.append('    ' + ','.join(str(b) for b in datos[i:i + 24]) + ',')
cpp = '''// AdditiveFactoryData.cpp
// (Lo escribe tools/aditivo_fabrica.py: los bancos aditivos de fábrica, en JSON comprimido. No se toca a mano.)
#include "AdditiveSynth.h"

namespace ss::additivefactory
{
namespace
{
const unsigned char bytes[] = {
%s
};
} // namespace

const unsigned char* data() { return bytes; }
int size() { return %d; }
} // namespace ss::additivefactory
''' % ('\n'.join(lineas), len(datos))
open(os.path.join(raiz, 'src', 'audio', 'AdditiveFactoryData.cpp'), 'w', encoding='utf-8').write(cpp)
print(len(bancos), 'bancos,', sum(len(b['sonidos']) for b in bancos), 'sonidos,', len(datos), 'bytes comprimidos')
