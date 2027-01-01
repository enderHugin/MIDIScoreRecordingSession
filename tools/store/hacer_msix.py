# hacer_msix.py
"""Arma la carpeta del paquete de la Microsoft Store (MSIX) de MIDI Score Recording Session.

    python tools/store/hacer_msix.py paquete --exe MIDIScoreRecordingSession.exe --sonidos GeneralUser-GS.sf2 --transkun dl-transkun

El programa es el mismo que el de fuera de la tienda: al arrancar desde el paquete sabe dónde está (src/util/Store.cpp)
y entonces no se actualiza solo ni descarga programas. Por eso aquí va DENTRO lo que fuera de la tienda se descarga:
los sonidos realistas (GeneralUser GS) y la transcripción de piano (Transkun y ONNX Runtime, que es un programa).

Nombre, editor, autor y título salen de tools/store/identidad.json (los da Partner Center al reservar el nombre);
la versión, de VERSION. Después, en Windows, makepri y makeappx hacen el .msix (ver .github/workflows/pages.yml).
"""
import argparse
import json
import re
import shutil
import sys
from pathlib import Path
from xml.sax.saxutils import escape

AQUI = Path(__file__).resolve().parent
RAIZ = AQUI.parent.parent

# Lo que el programa busca junto a su ejecutable: transkun/<nombre> (src/ui/PianoTranscriber.cpp, modelFiles)
MODELO = ["transkun.json", "transkun-frontend.bin", "transkun-backbone.onnx", "transkun-pairs.onnx", "transkun-heads.onnx",
          "LICENSE-transkun.txt"]


def version_paquete(version: str) -> str:
    """0.99.17 -> 0.99.17.0. La cuarta cifra la reserva la tienda y tiene que ser 0. Ojo: la tienda no admite que la
    primera sea 0, así que el primer envío tendrá que ser con la 1.0 o posterior (ver docs/TIENDA.md)."""
    partes = [int(p) for p in re.findall(r"\d+", version)][:3]
    while len(partes) < 3:
        partes.append(0)
    if any(p > 65535 for p in partes):
        raise SystemExit("versión fuera de lo que admite un paquete: " + version)
    return ".".join(str(p) for p in partes) + ".0"


def tam(carpeta: Path) -> float:
    return sum(f.stat().st_size for f in carpeta.rglob("*") if f.is_file()) / 1e6


def dibujos(destino: Path) -> None:
    """Los iconos del paquete, en las medidas que pide Windows, a partir del icono del programa."""
    from PIL import Image
    destino.mkdir(parents=True)
    icono = Image.open(RAIZ / "resources" / "icon.png").convert("RGBA")
    pequeno = Image.open(RAIZ / "resources" / "icon_small.png").convert("RGBA")  # 32 px: la misma hoja, simplificada

    def pon(nombre: str, ancho: int, alto: int, parte: float) -> None:
        lienzo = Image.new("RGBA", (ancho, alto), (0, 0, 0, 0))
        n = max(1, round(min(ancho, alto) * parte))
        origen = pequeno if n <= 32 else icono
        lienzo.alpha_composite(origen.resize((n, n), Image.LANCZOS), ((ancho - n) // 2, (alto - n) // 2))
        lienzo.save(destino / nombre)

    for escala in (100, 200):
        pon(f"Square150x150Logo.scale-{escala}.png", 150 * escala // 100, 150 * escala // 100, .62)
        pon(f"Square44x44Logo.scale-{escala}.png", 44 * escala // 100, 44 * escala // 100, .9)
        pon(f"Wide310x150Logo.scale-{escala}.png", 310 * escala // 100, 150 * escala // 100, .7)
        pon(f"StoreLogo.scale-{escala}.png", 50 * escala // 100, 50 * escala // 100, 1)
    for n in (16, 24, 32, 48, 256):
        for forma in ("", "_altform-unplated", "_altform-lightunplated"):
            pon(f"Square44x44Logo.targetsize-{n}{forma}.png", n, n, 1)


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("salida", help="carpeta del paquete (se borra y se vuelve a hacer)")
    ap.add_argument("--exe", required=True, help="MIDIScoreRecordingSession.exe")
    ap.add_argument("--sonidos", required=True, help="GeneralUser-GS.sf2 (su licencia se busca en documentation/LICENSE.txt, al lado)")
    ap.add_argument("--transkun", required=True, help="carpeta dl-transkun (tools/transkun/make_dl.py), o una con los mismos archivos")
    ap.add_argument("--version", help="por defecto, la del archivo VERSION")
    args = ap.parse_args()

    out = Path(args.salida)
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir(parents=True)
    version = args.version or (RAIZ / "VERSION").read_text(encoding="utf-8").strip()

    shutil.copy(args.exe, out / "MIDIScoreRecordingSession.exe")
    shutil.copy(RAIZ / "LICENSE", out / "LICENSE.txt")
    shutil.copy(RAIZ / "NOVEDADES.md", out / "NOVEDADES.md")
    shutil.copy(RAIZ / "resources" / "fonts" / "OFL.txt", out / "LICENCIA-FUENTE-BRAVURA.txt")
    (out / "VERSION").write_text(version + "\n", encoding="utf-8")
    # La marca de la versión de la tienda (la misma que en los demás programas): con ella el programa no se actualiza solo
    (out / "store.txt").write_text("Version de la Microsoft Store\n", encoding="utf-8")

    # Sonidos realistas: el programa los busca en sonidos/ junto al ejecutable (src/audio/GmMap.cpp)
    sonidos = Path(args.sonidos)
    (out / "sonidos").mkdir()
    shutil.copy(sonidos, out / "sonidos" / "GeneralUser-GS.sf2")
    for licencia in (sonidos.parent / "documentation" / "LICENSE.txt", sonidos.parent / "LICENCIA-GeneralUser-GS.txt"):
        if licencia.is_file():
            shutil.copy(licencia, out / "sonidos" / "LICENCIA-GeneralUser-GS.txt")
            break
    else:
        raise SystemExit("falta la licencia de GeneralUser GS junto a " + str(sonidos))

    # Transcripción de piano: el modelo y ONNX Runtime, en transkun/ junto al ejecutable
    tk = Path(args.transkun)
    (out / "transkun").mkdir()
    for nombre in MODELO:
        shutil.copy(tk / nombre, out / "transkun" / nombre)
    dll = tk / "win-x64" / "onnxruntime.dll"
    shutil.copy(dll if dll.is_file() else tk / "onnxruntime.dll", out / "transkun" / "onnxruntime.dll")
    if (tk / "LICENSE-onnxruntime.txt").is_file():
        shutil.copy(tk / "LICENSE-onnxruntime.txt", out / "transkun" / "LICENSE-onnxruntime.txt")
    else:
        raise SystemExit("falta LICENSE-onnxruntime.txt en " + str(tk))

    dibujos(out / "Assets")

    ide = json.loads((AQUI / "identidad.json").read_text(encoding="utf-8"))
    manifiesto = (AQUI / "AppxManifest.xml").read_text(encoding="utf-8")
    for clave, valor in (("NOMBRE", ide["nombre"]), ("EDITOR", ide["editor"]), ("AUTOR", ide["autor"]), ("TITULO", ide["titulo"]),
                         ("DESCRIPCION", ide["descripcion"]), ("VERSION", version_paquete(version))):
        manifiesto = manifiesto.replace("@%s@" % clave, escape(valor, {'"': "&quot;"}))
    if "@" in re.sub(r"<!--.*?-->", "", manifiesto, flags=re.S):
        raise SystemExit("queda algo sin rellenar en el manifiesto")
    (out / "AppxManifest.xml").write_text(manifiesto, encoding="utf-8")

    # El paquete no lleva los datos del instalador de fuera de la tienda (con ellos el programa se actualizaría solo)
    assert not (out / "install_info.json").exists()
    print("paquete %s (%s): %.0f MB sin comprimir" % (version_paquete(version), ide["nombre"], tam(out)))
    for f in sorted(out.rglob("*")):
        if f.is_file() and f.parent.name != "Assets":
            print("  %8.1f MB  %s" % (f.stat().st_size / 1e6, f.relative_to(out).as_posix()))


if __name__ == "__main__":
    sys.exit(main())
