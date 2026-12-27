# midi.py
"""Dos teclados MIDI (virtuales): asignarlos, guardar, salir y volver; y desenchufar y enchufar en marcha."""
import re
src = (__import__('pathlib').Path(__file__).parent / 'prueba.py').read_text(encoding='utf-8').split("exec((here / 'pasos.py')")[0]
src = src.replace("(here / 'gugs' / 'GeneralUser-GS.sf2').read_bytes()", "b'INAM' + bytes(20)")
exec(src)
exec((here / 'pasos2.py').read_text(encoding='utf-8'))
exp = here / 'eb' / 'Release' / 'exp.exe'
ports = {}
def enchufa(name):
    ports[name] = subprocess.Popen([str(exp), 'port', name, '900', 'notes']); time.sleep(3)
def desenchufa(name):
    ports.pop(name).kill(); time.sleep(3)
def tres():
    body = '<N s="0" l="480" p="60" v="80"/>'
    tr = ''.join(f'<Track id="{i}" name="Pista {i}" channel="{i}" program="{p}">{body}</Track>' for i, p in ((1, 0), (2, 14), (3, 6)))
    p = work / 'tres.session'
    p.write_text('<?xml version="1.0" encoding="UTF-8"?>\n<MIDIScoreRecordingSession version="1" tempo="120.0" timeSigNum="4" timeSigDen="4" keyFifths="0" ppq="480">' + tr + '</MIDIScoreRecordingSession>', encoding='utf-8')
    return p
def reinicia(files):
    main() and main().close(); time.sleep(3)
    subprocess.run(['taskkill', '/im', 'MIDIScoreRecordingSession.exe'], capture_output=True); time.sleep(3)
    subprocess.run(['taskkill', '/f', '/im', 'MIDIScoreRecordingSession.exe'], capture_output=True); time.sleep(1)
    subprocess.Popen([str(exe)] + [str(f) for f in files]); time.sleep(9)
def guardado(p):
    t = p.read_text(encoding='utf-8'); return re.findall(r'<Track id="(\d+)"|<MidiInput name="([^"]*)"', t)
def ajuste(k):
    f = state / 'MIDIScoreRecordingSession.settings'
    t = f.read_text(encoding='utf-8', errors='replace') if f.exists() else ''
    m = re.search(k + r'" val="([^"]*)"', t); return m.group(1) if m else None
exec((here / 'pasos3.py').read_text(encoding='utf-8'))
for f in list(state.glob('*.log')) + list(state.glob('*.settings')) + list(work.glob('tres*')): shutil.copy(f, out / f.name)
