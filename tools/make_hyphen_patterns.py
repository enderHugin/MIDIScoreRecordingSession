# make_hyphen_patterns.py
# Genera src/model/HyphenPatterns.cpp con los patrones de separación silábica de TeX (hyph-utf8,
# https://github.com/hyphenation/tex-hyphen) de los idiomas con licencia permisiva.
# Uso: python3 tools/make_hyphen_patterns.py carpeta_con_los_txt
# (los .txt están en hyph-utf8/tex/generic/hyph-utf8/patterns/txt/)
import sys, os

LANGS = [  # (identificador, archivo, licencia)
    ("en", "en-us", "Copyright (C) 1990, 2004, 2005 Gerard D.C. Kuiken. Copying and distribution of this file, with or without modification, are permitted in any medium without royalty provided the copyright notice and this notice are preserved."),
    ("de", "de-1996", "Copyright (c) 2013-2024 Deutschsprachige Trennmustermannschaft. MIT licence."),
    ("fr", "fr", "Copyright (C) 1994-2002 Daniel Flipo, Bernard Gaulle, 2016 Arthur Reutenauer. MIT licence."),
    ("pt", "pt", "Copyright (C) 1987, 1994, 1996, 2015 Pedro J. de Rezende, J. Joao Dias Almeida, 2024 Leonardo Araujo and Aline Benevides. BSD 3-clause licence."),
    ("la", "la", "Copyright (C) 1999-2016 Claudio Beccari. MIT licence."),
]

def c_array(name, words):
    # Trozos cortos: Visual C++ no admite literales de más de 64 KB
    text = " ".join(words)
    chunks, cur = [], ""
    for w in text.split(" "):
        if len(cur.encode("utf-8")) + len(w.encode("utf-8")) > 8000:
            chunks.append(cur)
            cur = ""
        cur += (" " if cur else "") + w
    if cur:
        chunks.append(cur)
    body = ",\n    ".join('"' + c.replace("\\", "\\\\").replace('"', '\\"') + ' "' for c in chunks)
    return "static const char* const %s[] = {\n    %s%snullptr };" % (name, body, ",\n    " if body else "")

def main(folder):
    lines = ["// HyphenPatterns.cpp", "// Generado por tools/make_hyphen_patterns.py: no editar a mano.",
             "// Patrones de separación silábica de hyph-utf8 (https://github.com/hyphenation/tex-hyphen).", "",
             '#include "Hyphenation.h"', "", "namespace ss::hyphen", "{"]
    for ident, name, licence in LANGS:
        pats = open(os.path.join(folder, "hyph-%s.pat.txt" % name), encoding="utf-8").read().split()
        hyp_path = os.path.join(folder, "hyph-%s.hyp.txt" % name)
        hyps = open(hyp_path, encoding="utf-8").read().split() if os.path.exists(hyp_path) else []
        lines.append("// %s: %s" % (name, licence))
        lines.append(c_array(ident + "_patterns", pats))
        lines.append(c_array(ident + "_exceptions", hyps))
        lines.append("")
    lines.append("static juce::String join (const char* const* parts)")
    lines.append("{")
    lines.append("    juce::String s;")
    lines.append("    for (; *parts != nullptr; ++parts)")
    lines.append("        s << juce::String::fromUTF8 (*parts);")
    lines.append("    return s;")
    lines.append("}")
    lines.append("")
    lines.append("juce::String patternsFor (const juce::String& language, bool exceptions)")
    lines.append("{")
    for ident, _, _ in LANGS:
        lines.append('    if (language == "%s") return join (exceptions ? %s_exceptions : %s_patterns);' % (ident, ident, ident))
    lines.append("    return {};")
    lines.append("}")
    lines.append("} // namespace ss::hyphen")
    open("src/model/HyphenPatterns.cpp", "w", encoding="utf-8").write("\n".join(lines) + "\n")

main(sys.argv[1])
