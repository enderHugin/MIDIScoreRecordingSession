# pasos2.py: preparar la obra con el plugin puesto
def ids(): return [(c[:4] if c.startswith('JUCE') else c, t) for c, t, w in windows() if 'CASCADIA' not in c and c != 'Progman' and 'System Prop' not in t]
def cl(x, y, wait=.6, b='left', n=1):
    g.moveTo(x, y); time.sleep(.15)
    for i in range(n): g.mouseDown(button=b); time.sleep(.05); g.mouseUp(button=b); time.sleep(.08)
    time.sleep(wait)
def rect(parte):
    for c, t, w in windows():
        if parte in t: return w.rectangle()
from ctypes import wintypes
class GTI(ctypes.Structure): _fields_ = [('cbSize', wintypes.DWORD), ('flags', wintypes.DWORD)] + [(k, wintypes.HWND) for k in ('active', 'focus', 'capture', 'menu', 'move', 'caret')] + [('rc', wintypes.RECT)]
def foco():
    u = ctypes.windll.user32; i = GTI(); i.cbSize = ctypes.sizeof(i); u.GetGUIThreadInfo(0, ctypes.byref(i))
    def n(h):
        a = ctypes.create_unicode_buffer(200); b = ctypes.create_unicode_buffer(200); u.GetClassNameW(h, a, 200); u.GetWindowTextW(h, b, 200); return f'{h} {a.value} «{b.value}»'
    return f'activa {n(i.active)}; foco {n(i.focus)}; cursor {i.caret}'
from pywinauto.keyboard import send_keys
def tecla(nombre, que, espera=1.5):
    antes = log(); v = ids(); f = foco(); send_keys(que, pause=.1); time.sleep(espera); d = ids()
    print(f'{nombre}: {f}\n    -> {log()[len(antes):].strip() or "nada en el registro"}; ventanas nuevas {[x for x in d if x not in v]}, cerradas {[x for x in v if x not in d]}')
def con_plugin():
    start([session('a.session')], False); cl(758, 168)
    main().set_focus(); cl(35, 511, 2); cl(313, 669, 2); cl(323, 650, 2); cl(455, 533, 9); cl(993, 28, 1); cl(35, 511, 2); g.write('eco', interval=.05); time.sleep(1); g.press('enter'); time.sleep(4)
    return rect('Eco')
def cierra_config():
    r = rect('Configuraci')
    if r: cl(r.right - 26, r.top + 20, .8)
