# pasos3.py
def ajustes(x, n, tag):
    main().set_focus(); cl(x, 680, .6); cl(175, 35, .8); cl(395, 246, 2)
    r = rect(f'Pista {n} '); print(tag, r)
    cl(228, 189, 1); return r
def asigna(x, n, y):
    ajustes(x, n, f'asigna {n}'); cl(351, 206, .8); cl(382, y, .8); shot(f'asigna{n}'); cl(630, 678, 1)
def novedades(tag):
    global visto
    l = log(); print(tag, '->', l[visto:].strip() or 'nada'); visto = len(l)
f = tres(); visto = 0
enchufa('SMK25'); enchufa('SMK25 B')
start([f], False); novedades('arranque')
asigna(88, 2, 234); asigna(168, 3, 258)
main().set_focus(); send_keys('^s'); time.sleep(3); cl(470, 107, .1); print('guardado', guardado(f))
for w in windows():
    if 'pasos' in w[1]: w[2].close()
time.sleep(1); shot('los_dos')
for i in range(3):
    desenchufa('SMK25'); time.sleep(2); novedades(f'fuera A {i}'); shot(f'sin_A{i}')
    enchufa('SMK25'); time.sleep(2); novedades(f'vuelve A {i}'); shot(f'con_A{i}')
desenchufa('SMK25'); desenchufa('SMK25 B'); novedades('fuera los dos'); shot('sin_nada')
enchufa('SMK25'); enchufa('SMK25 B'); novedades('vuelven los dos'); shot('vuelven')
ajustes(88, 2, 'ventana 2'); shot('ventana2'); cl(738, 678, 1)
reinicia([f]); visto = 0; novedades('reinicio'); time.sleep(2); shot('reinicio'); ajustes(88, 2, 'vuelve 2'); shot('vuelve2'); cl(738, 678, 1); ajustes(168, 3, 'vuelve 3'); shot('vuelve3'); cl(738, 678, 1)
# arrancar sin nada y enchufar
main().close(); time.sleep(4); desenchufa('SMK25'); desenchufa('SMK25 B')
reinicia([f]); visto = 0; novedades('sin nada'); enchufa('SMK25'); time.sleep(2); novedades('llega A'); enchufa('SMK25 B'); time.sleep(2); novedades('llega B'); shot('llegan')
print(ajuste('tecladosMidi'))
