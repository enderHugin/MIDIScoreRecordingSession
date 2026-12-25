<!-- LEEME.md -->
# msfa: el motor FM de seis operadores (compatible con el DX7)

De *music-synthesizer-for-android* (© Google, https://github.com/google/music-synthesizer-for-android), en la versión
mejorada que lleva Dexed (© Pascal Gauthier, https://github.com/asb2m10/dexed, carpeta `source/msfa`). Licencia Apache 2.0
(ver `LICENSE`).

Cambios aquí: `#pragma once` en cuatro cabeceras; fuera el portamento, las afinaciones (MTS, Scala) y el registro de depuración; `dx7note` toma la nota ya
transportada. Se compila todo junto dentro de un espacio de nombres propio, desde `src/audio/Dx7Engine.cpp`.
