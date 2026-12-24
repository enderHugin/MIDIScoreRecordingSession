# atajos_completos.py
"""Que a todo se le pueda poner un atajo: cada orden de los menús tiene que estar entre las funciones de los atajos, y
ningún identificador puede repetirse.   python3 tools/atajos_completos.py"""
import re, sys

h = open("src/ui/MainComponent.h", encoding="utf-8").read()
i = h.index("cmdNew = 1")
ordenes = re.findall(r"\bcmd\w+", re.sub(r"//.*", "", h[i:h.index("};", i)]))
lista = open("src/ui/MainShortcuts.cpp", encoding="utf-8").read() + open("src/ui/MainActions.cpp", encoding="utf-8").read()
# Las que solo abren una sección de Configuración salen todas en «Abrir Configuración por...»; cmdMemory no hace nada
SIN = {"cmdMemory", "cmdOptions", "cmdConfigPlay", "cmdConfigEdit", "cmdConfigMidi", "cmdConfigLook", "cmdConfigComputer", "cmdTouchAid", "cmdSettingsSync"}
faltan = [c for c in ordenes if c not in SIN and not re.search(rf"\b{c}\b", lista)]
ids = re.findall(r'(?:cmd|fn|edit|fixed|view|command|pair|selected|level|flag|masterLevel) \((?:\w+, )?"([a-z_0-9.]+)"', lista)
repetidos = sorted({x for x in ids if ids.count(x) > 1})
print(len(ordenes), "órdenes; sin atajo posible:", faltan or "ninguna", "; repetidos:", repetidos or "ninguno")
sys.exit(1 if faltan or repetidos else 0)
