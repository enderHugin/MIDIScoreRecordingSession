# pasos.py: la búsqueda de plugins, y si la ventana responde mientras
exec((here / 'pasos2.py').read_text(encoding='utf-8'))
u = ctypes.windll.user32
def responde():
    h = main().handle; r = ctypes.c_size_t(); t = time.time()
    ok = u.SendMessageTimeoutW(h, 0, 0, 0, 2, 5000, ctypes.byref(r)); return (time.time() - t) * 1000 if ok else 5000
start([session('a.session')], False); cl(758, 168)
main().set_focus(); cl(35, 511, 2); cl(313, 669, 2); shot('plugins'); print(ids())
r = rect('Configuraci'); print(r)
cl(r.left + 300, r.bottom - 38, 2); shot('carpetas'); print(ids()); g.press('enter')
peor = 0; T = time.time()
for i in range(120):
    m = responde(); peor = max(peor, m); time.sleep(.25)
    if i in (4, 40, 80): shot(f'busca{i}')
    if '— ' in '' : pass
    if 'terminada' in (state / 'plugins-registro.txt').read_text(encoding='utf-8', errors='replace') if (state / 'plugins-registro.txt').exists() else False: break
shot('fin'); print('duró', round(time.time() - T, 1), 's; la ventana tardó en responder, como mucho,', round(peor), 'ms')
print((state / 'plugins-registro.txt').read_text(encoding='utf-8', errors='replace')); print(log()[-700:])
