# prueba.py
"""Con una obra con cambios, abrir otra: ¿sale el diálogo de abrir de Windows?"""
import ctypes, glob, json, os, pathlib, shutil, subprocess, sys, time
import pyautogui as g
from pywinauto import Desktop
g.FAILSAFE = False
g.PAUSE = 0.05
here = pathlib.Path(__file__).parent.resolve()
out = here / 'capturas'; out.mkdir(exist_ok=True)
exe = next((here / 'exe').rglob('MIDIScoreRecordingSession*.exe'))
state = pathlib.Path(os.environ['APPDATA']) / 'MIDIScoreRecordingSession'
work = here / 'obras'; work.mkdir(exist_ok=True)
data = bytearray((here / 'gugs' / 'GeneralUser-GS.sf2').read_bytes())
i = data.find(b'INAM'); data[i + 8:i + 12] = b'Otro'
(work / 'otro.sf2').write_bytes(data)
n = [0]

def session(name, notes=8):
    body = ''.join(f'<N s="{k*480}" l="480" p="{60+k}" v="80"/>' for k in range(notes))
    p = work / name
    p.write_text('<?xml version="1.0" encoding="UTF-8"?>\n<MIDIScoreRecordingSession version="1" tempo="120.0" timeSigNum="4" timeSigDen="4" keyFifths="0" ppq="480">'
                 f'<Track id="1" name="{name}" channel="1" program="0">{body}</Track></MIDIScoreRecordingSession>', encoding='utf-8')
    return p

def windows():
    r = []
    for w in Desktop(backend='win32').windows():
        try:
            if w.is_visible() and w.window_text() and w.rectangle().width() > 0:
                r.append((w.class_name(), w.window_text(), w))
        except Exception: pass
    return r

def shot(tag):
    n[0] += 1
    g.screenshot(str(out / f'{n[0]:02d}_{tag}.png'))

def dialogs(): return [t for c, t, w in windows() if c == '#32770']

def wait_dialog(secs=8):
    t = time.time()
    while time.time() - t < secs:
        if dialogs(): return dialogs()
        time.sleep(.2)
    return []

def start(files, sf2):
    subprocess.run(['taskkill', '/f', '/im', 'MIDIScoreRecordingSession.exe'], capture_output=True)
    time.sleep(1)
    shutil.rmtree(state, ignore_errors=True); state.mkdir(parents=True)
    if sf2:
        (state / 'mapa-gm.json').write_text(json.dumps({'tipo': 'mapa-gm-midi-score-recording-session', 'version': 1, 'soundfont': str(work / 'otro.sf2'), 'setNuevas': 'sf2'}), encoding='utf-8')
    subprocess.Popen([str(exe)] + [str(f) for f in files])
    time.sleep(9)
    g.press('esc'); time.sleep(.5)

def main():
    for c, t, w in windows():
        if 'MIDI Score' in t and w.rectangle().width() > 500: return w

def log(): 
    f = state / 'registro.log'
    return f.read_text(encoding='utf-8', errors='replace') if f.exists() else ''

exec((here / 'pasos.py').read_text(encoding='utf-8'))
for f in state.glob('*.log'): shutil.copy(f, out / f.name)
