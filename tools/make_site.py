# make_site.py
"""Monta la página de descarga de MIDIScoreRecordingSession para GitHub Pages.

Uso:
    python tools/make_site.py --exe ruta/MIDIScoreRecordingSession.exe --base https://enderhugin.github.io/MIDIScoreRecordingSession --out _site

Genera (igual que py-installer en los otros proyectos):
    _site/index.html                      página de descarga (detecta el sistema)
    _site/favicon.png                     icono
    _site/NOVEDADES.md                    novedades
    _site/dl/midi-score-recording-session-instalar.cmd    instalador de Windows (sin administrador)
    _site/dl/MIDIScoreRecordingSession-windows-x64.zip el programa (lo descarga el instalador)
    _site/dl/update.json                  versión, huellas sha256 y novedades
    _site/dl/VERSION
"""
import argparse
import hashlib
import html
import json
import re
import shutil
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
APP_ID = "MIDIScoreRecordingSession"
APP_NAME = "MIDI Score Recording Session"
DESCRIPTION = "Secuenciador MIDI con partitura, al estilo de Midisoft Recording Session, con plugins VST3"
PUBLISHER = "enderHugin"
REPO = "https://github.com/enderHugin/MIDIScoreRecordingSession"
ZIP_NAME = "MIDIScoreRecordingSession-windows-x64.zip"
INSTALLER_NAME = "midi-score-recording-session-instalar.cmd"

# Tipos de archivo: los .session son nuestros (doble clic);
# los MIDI aparecen en "Abrir con".
ASSOCIATIONS = [
    {"progid": "MIDIScoreRecordingSession.session", "exts": [".session"], "desc": "Obra de MIDI Score Recording Session", "own": True},
    {"progid": "MIDIScoreRecordingSession.mid", "exts": [".mid", ".midi", ".kar", ".rmi"], "desc": "Archivo MIDI", "own": False},
]


def ps_string(value: str) -> str:
    return "'" + value.replace("'", "''") + "'"


def ps_assoc(entries) -> str:
    items = []
    for a in entries:
        exts = ", ".join(ps_string(e) for e in a["exts"])
        items.append("@{ progid = %s; exts = @(%s); desc = %s; own = $%s }"
                     % (ps_string(a["progid"]), exts, ps_string(a["desc"]), "true" if a["own"] else "false"))
    return "@(" + ", ".join(items) + ")"


def latest_notes(text: str) -> str:
    """Primera sección de NOVEDADES.md (la de la versión actual)."""
    parts = re.split(r"^## ", text, flags=re.M)
    return ("## " + parts[1]).strip() if len(parts) > 1 else ""


def sha256(path: Path) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def updater_version() -> str:
    """Versión del actualizador integrado (src/update/Updater.h), como "updater" en los programas en Python."""
    text = (ROOT / "src" / "update" / "Updater.h").read_text(encoding="utf-8")
    m = re.search(r'kUpdaterVersion = "([^"]+)"', text)
    return m.group(1) if m else "?"


def markdown_html(md: str) -> str:
    """Lo poco de Markdown que usan las instrucciones: títulos, párrafos, listas (- y 1.), bloques de
    código (```), `código`, **negrita** y direcciones."""
    def inline(t: str) -> str:
        t = html.escape(t)
        t = re.sub(r"`([^`]+)`", r"<code>\1</code>", t)
        t = re.sub(r"\*\*(.+?)\*\*", r"<strong>\1</strong>", t)
        return re.sub(r"(https?://[^\s<]+[^\s<.,;:)])", r'<a href="\1">\1</a>', t)
    out, para, items, kind, code, start = [], [], [], "", None, 1
    def flush():
        nonlocal para, items, kind
        if para:
            out.append("<p>" + inline(" ".join(para)) + "</p>")
            para = []
        if items:
            # (una lista numerada que sigue tras un bloque de código empieza en su número)
            opening = "<ol start=\"" + str(start) + "\">" if kind == "ol" and start != 1 else "<" + kind + ">"
            out.append(opening + "".join("<li>" + inline(i) + "</li>" for i in items) + "</" + kind + ">")
            items = []
    for line in md.splitlines():
        if code is not None:
            if line.startswith("```"):
                out.append("<pre><code>" + html.escape("\n".join(code)) + "</code></pre>")
                code = None
            else:
                code.append(line)
            continue
        if line.startswith("<!--"):
            continue
        if line.startswith("```"):
            flush()
            code = []
        elif line.startswith("#"):
            flush()
            level = len(line) - len(line.lstrip("#"))
            out.append("<h" + str(level) + ">" + inline(line.lstrip("#").strip()) + "</h" + str(level) + ">")
        elif re.match(r"^(- |\d+\. )", line):
            if para:
                flush()
            new_kind = "ul" if line.startswith("- ") else "ol"
            if items and new_kind != kind:
                flush()
            if not items:
                number = re.match(r"^(\d+)\. ", line)
                start = int(number.group(1)) if number else 1
            kind = new_kind
            items.append(re.sub(r"^(- |\d+\. )", "", line))
        elif not line.strip():
            flush()
        else:
            if items:
                items[-1] += " " + line.strip()
            else:
                para.append(line.strip())
    flush()
    return "\n".join(out)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True, help="MIDIScoreRecordingSession.exe compilado para Windows")
    ap.add_argument("--base", required=True, help="dirección pública de la página (sin / al final)")
    ap.add_argument("--out", default="_site")
    ap.add_argument("--version", help="publicar con otra versión (solo para probar el actualizador)")
    ap.add_argument("--sounds", help="GeneralUser-GS.sf2: los sonidos realistas (el instalador y la web los descargan aparte)")
    ap.add_argument("--linux", help="carpeta con los .deb de Debian (tools/make_deb.sh): van a dl/linux/, con sus instrucciones")
    args = ap.parse_args()

    version = args.version or (ROOT / "VERSION").read_text(encoding="utf-8").strip()
    base = args.base.rstrip("/")
    out = Path(args.out)
    dl = out / "dl"
    if out.exists():
        shutil.rmtree(out)
    dl.mkdir(parents=True)

    # 1) el programa empaquetado
    zip_path = dl / ZIP_NAME
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as z:
        z.write(args.exe, "MIDIScoreRecordingSession.exe")
        z.write(ROOT / "README.md", "README.md")
        z.write(ROOT / "LICENSE", "LICENSE.txt")
        z.write(ROOT / "NOVEDADES.md", "NOVEDADES.md")
        z.writestr("VERSION", version + "\n")
        z.write(ROOT / "resources" / "fonts" / "OFL.txt", "LICENCIA-FUENTE-BRAVURA.txt")
    zip_sha = sha256(zip_path)

    # Sonidos realistas: aparte del programa (32 MB), así las actualizaciones no los vuelven a bajar
    sounds_sha, sounds_size = "", 0
    if args.sounds:
        sdir = dl / "sonidos"
        sdir.mkdir(parents=True, exist_ok=True)
        target = sdir / "GeneralUser-GS.sf2"
        shutil.copyfile(args.sounds, target)
        lic = Path(args.sounds).parent / "documentation" / "LICENSE.txt"
        if lic.exists():
            shutil.copyfile(lic, sdir / "LICENCIA-GeneralUser-GS.txt")
        sounds_sha, sounds_size = sha256(target), target.stat().st_size

    # 2) el instalador con su configuración
    config = "\n".join([
        "$AppId = " + ps_string(APP_ID),
        "$AppName = " + ps_string(APP_NAME),
        "$Folder = " + ps_string(APP_ID),
        "$Exe = 'MIDIScoreRecordingSession.exe'",
        "$Version = " + ps_string(version),
        "$Base = " + ps_string(base),
        "$ZipName = " + ps_string(ZIP_NAME),
        "$ZipSha256 = " + ps_string(zip_sha),
        "$SoundsSha256 = " + ps_string(sounds_sha),
        "$Publisher = " + ps_string(PUBLISHER),
        "$Description = " + ps_string(DESCRIPTION),
        "$Desktop = $true",
        "$Assoc = " + ps_assoc(ASSOCIATIONS),
    ])
    template = (ROOT / "installer" / "install-windows.cmd").read_text(encoding="utf-8")
    if "# @@CONFIG@@" not in template:
        raise SystemExit("falta '# @@CONFIG@@' en la plantilla del instalador")
    installer = template.replace("# @@CONFIG@@", config)
    installer = installer.replace(":: install-windows.cmd", ":: " + INSTALLER_NAME, 1)
    # cmd.exe necesita saltos de línea de Windows
    installer = installer.replace("\r\n", "\n").replace("\n", "\r\n")
    (dl / INSTALLER_NAME).write_bytes(installer.encode("utf-8"))

    # 3) update.json y VERSION (para comprobar actualizaciones)
    notes_md = (ROOT / "NOVEDADES.md").read_text(encoding="utf-8")
    (dl / "VERSION").write_text(version + "\n", encoding="utf-8")
    update = {
        "id": APP_ID,
        "name": APP_NAME,
        "version": version,
        "files": {
            ZIP_NAME: {"sha256": zip_sha, "size": zip_path.stat().st_size},
            INSTALLER_NAME: {"sha256": sha256(dl / INSTALLER_NAME), "size": (dl / INSTALLER_NAME).stat().st_size},
        },
        "notes": latest_notes(notes_md),
        "updater": updater_version(),
        "installer": base + "/dl/" + INSTALLER_NAME,
    }
    (dl / "update.json").write_text(json.dumps(update, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    # Debian: los .deb y una página con las instrucciones (también sin conexión: INSTALAR.md)
    linux_url = ""
    if args.linux:
        ldir = dl / "linux"
        ldir.mkdir(parents=True, exist_ok=True)
        debs = sorted(Path(args.linux).glob("*.deb"), key=lambda d: (len(d.name), d.name))  # el programa, primero
        for deb in debs:
            shutil.copyfile(deb, ldir / deb.name)
        # Para instalar y actualizar con un script: la última versión (lo que mira instalar.sh) y el script
        main_deb = debs[0]
        (ldir / "ultima.txt").write_text("version=" + version + "\narchivo=" + main_deb.name + "\nsha256="
                                         + sha256(ldir / main_deb.name) + "\n", encoding="utf-8")
        shutil.copyfile(ROOT / "installer" / "instalar-linux.sh", ldir / "instalar.sh")
        desktop = "instalar-midi-score-recording-session.desktop"  # el mismo, de doble clic
        shutil.copyfile(ROOT / "installer" / desktop, ldir / desktop)
        md = (ROOT / "installer" / "linux-instrucciones.md").read_text(encoding="utf-8").replace("__VERSION__", version)
        md = md.replace("<!-- linux-instrucciones.md -->", "<!-- INSTALAR.md -->", 1)
        (ldir / "INSTALAR.md").write_text(md, encoding="utf-8")
        files = "".join('<li><a href="' + html.escape(d.name) + '" download>' + html.escape(d.name) + "</a> ("
                        + str(round(d.stat().st_size / 1048576)) + " MB)</li>" for d in debs)
        files += '<li><a href="INSTALAR.md" download>INSTALAR.md</a> (estas instrucciones)</li>'
        files += ('<li><a href="' + desktop + '" download>' + desktop + '</a> (otra forma, con internet: doble clic, '
                  'tu contraseña, y lo descarga, lo instala y lo mantiene al día)</li>')
        files += '<li><a href="instalar.sh">instalar.sh</a> (lo mismo, para la terminal)</li>'
        linux_page = (ROOT / "installer" / "linux.html").read_text(encoding="utf-8")
        linux_page = (linux_page.replace("__NAME__", html.escape(APP_NAME))
                                .replace("__VERSION__", html.escape(version))
                                .replace("__FILES__", files)
                                .replace("__BODY__", markdown_html(md)))
        (ldir / "index.html").write_text(linux_page, encoding="utf-8")
        linux_url = base + "/dl/linux/"

    # 4) la página
    shutil.copy(ROOT / "resources" / "icon.png", out / "favicon.png")
    shutil.copy(ROOT / "docs" / "captura.png", out / "captura.png")
    shutil.copy(ROOT / "NOVEDADES.md", out / "NOVEDADES.md")
    app = {
        "name": APP_NAME,
        "os": ["windows"] + (["linux"] if linux_url else []),
        "installers": {"windows": base + "/dl/" + INSTALLER_NAME, **({"linux": linux_url} if linux_url else {})},
        "repo": REPO,
    }
    # datos para buscadores: nombre y sus variantes, para que Google lo encuentre se escriba como se escriba
    ld = {
        "@context": "https://schema.org", "@type": "SoftwareApplication",
        "name": APP_NAME,
        "alternateName": ["MIDIScoreRecordingSession", "MIDI Score Recording", "Score Recording Session",
                          "ScoreRecordingSession", "Score Session"],
        "description": DESCRIPTION, "url": base + "/", "image": base + "/captura.png",
        "operatingSystem": "Windows 11", "applicationCategory": "MultimediaApplication",
        "softwareVersion": version, "isAccessibleForFree": True,
        "offers": {"@type": "Offer", "price": "0", "priceCurrency": "EUR"},
        "codeRepository": REPO, "downloadUrl": base + "/dl/" + INSTALLER_NAME,
    }
    page = (ROOT / "installer" / "index.html").read_text(encoding="utf-8")
    notes_html = "".join("<li>" + html.escape(re.sub(r"\*\*(.+?)\*\*", r"\1", line[2:])) + "</li>"
                         for line in latest_notes(notes_md).splitlines() if line.startswith("- "))
    page = (page.replace("__NAME__", html.escape(APP_NAME))
                .replace("__DESCRIPTION__", html.escape(DESCRIPTION))
                .replace("__VERSION__", html.escape(version))
                .replace("__NOTES__", notes_html)
                .replace("__APP_JSON__", json.dumps(app, ensure_ascii=False))
                .replace("__LD_JSON__", json.dumps(ld, ensure_ascii=False).replace("</", "<\\/"))
                .replace("__BASE__", base))
    (out / "index.html").write_text(page, encoding="utf-8")
    (out / ".nojekyll").write_text("", encoding="utf-8")
    (out / "sitemap.xml").write_text(
        '<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n'
        "  <url><loc>" + base + "/</loc></url>\n</urlset>\n", encoding="utf-8")

    print("versión", version, "| zip", zip_path.stat().st_size, "bytes | sha256", zip_sha)


if __name__ == "__main__":
    main()
