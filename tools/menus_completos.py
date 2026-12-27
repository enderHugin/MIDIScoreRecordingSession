# menus_completos.py
"""Que ninguna orden se quede sin sitio: las de los menús de una versión anterior tienen que estar en los de ahora
o en el panel de Configuración.   python3 tools/menus_completos.py <revisión de git anterior>"""
import re, subprocess, sys

RUTA = "src/ui/MainComponent.cpp"

# Las que cambian de forma: qué tiene que haber en el panel (o en otra ventana) para darlas por puestas
EN_OTRO_SITIO = {
    "cmdPlayResume": (RUTA, "PlayFrom::Resume :"), "cmdAutoRewind": (RUTA, "PlayFrom::LastStart :"), "cmdPlaySongStart": (RUTA, "PlayFrom::SongStart; saveOptions"),
    "cmdPasteAsk": (RUTA, 'setValue ("pegarSobreNotas", i)'), "cmdPasteOver": (RUTA, 'setValue ("pegarSobreNotas", i)'), "cmdPasteNew": (RUTA, 'setValue ("pegarSobreNotas", i)'),
    "cmdTrackCloseAsk": (RUTA, 'setValue ("pistaSinAplicar", i)'), "cmdTrackCloseApply": (RUTA, 'setValue ("pistaSinAplicar", i)'),
    "cmdTrackCloseDiscard": (RUTA, 'setValue ("pistaSinAplicar", i)'),
    "cmdFileAssociations": (RUTA, "make_unique<FileAssociationsPanel>"),
    "cmdRelief": ("src/ui/ThemeEditor.cpp", "theme.relief = reliefToggle"),
    "cmdTrackRechannel": ("src/ui/TrackWindow.cpp", "t.channel = c;"), "cmdInstrumentChooser": ("src/ui/TrackWindow.cpp", "make_unique<InstrumentChooser>"),
}

def trozo(s, desde, hasta):
    i = s.index(desde)
    return s[i:s.index(hasta, i)]

def ordenes(s):
    menu = trozo(s, "juce::PopupMenu MainComponent::getMenuForIndex", "\nvoid MainComponent::menuItemSelected")
    return {c: t for c, t in re.findall(r'[iI]tem \((cmd\w+),\s*(?:txt \()?(?:mine \? )?"([^"]*)"', menu)}

antes = subprocess.run(["git", "show", f"{sys.argv[1]}:{RUTA}"], capture_output=True, text=True, check=True).stdout
ahora = open(RUTA, encoding="utf-8").read()
viejas, menus = ordenes(antes), ordenes(ahora)
panel = trozo(ahora, "MainComponent::configSections()", "\nvoid MainComponent::showMetricAccentsSettings")
invocar = trozo(ahora, "void MainComponent::invoke (int command)", "\n}\n")
faltan = []
for c, texto in viejas.items():
    if c in menus: donde = "menú"
    elif re.search(rf"\b{c}\b", panel): donde = "panel"
    elif c in EN_OTRO_SITIO and EN_OTRO_SITIO[c][1] in open(EN_OTRO_SITIO[c][0], encoding="utf-8").read(): donde = "otro"
    else: donde = ""; faltan.append(c)
    if donde != "menú": print(f"{donde or 'FUERA':6} {c:26} {texto}")
    if not re.search(rf"case {c}\b", invocar): print("       ¡sin acción!", c)
print(len(viejas), "órdenes antes;", len(faltan), "sin sitio")
sys.exit(1 if faltan else 0)
