// Library.h
#pragma once
#include "WebRequest.h"
#include <juce_graphics/juce_graphics.h>
#include <map>
#include <memory>
#include <vector>

namespace ss::library
{
/** Biblioteca compartida de MIDIs en GitHub. Cada usuario tiene su propio repositorio público
    «msrs-biblioteca» (con el tema «msrs-biblioteca», para que los demás lo encuentren). Dentro, sus
    carpetas (clasificaciones) con sus archivos, y «valoraciones.json» con las estrellas (1-5) que ha
    dado a archivos de otros. Leer no necesita cuenta; escribir (solo en el suyo) necesita un token. */
struct Entry
{
    juce::String owner, path, sha;
    juce::int64 size = 0;
    juce::String folder() const { return path.containsChar ('/') ? path.upToLastOccurrenceOf ("/", false, false) : juce::String(); }
    juce::String name() const { return path.fromLastOccurrenceOf ("/", false, false); }
    juce::String key() const { return owner + "/" + path; }   // para las valoraciones
};

/** Lo que guarda la biblioteca, por separado: la música (en la raíz, como siempre), los temas
    (carpeta «temas») y los instrumentos (carpeta «instrumentos»). Al explorar uno no se ven los otros. */
enum class Category { Music, Themes, Instruments };
/** Temas sin dueño (su autor los quitó de su lista): limbo/temas/... en su repositorio, a la vista de
    todos hasta que nadie los use (lo que usa cada uno: temas-usados.json en su repositorio). */
constexpr const char* limboRoot = "limbo";
constexpr const char* usedThemesFile = "temas-usados.json";
constexpr const char* limboUser = "*sin-dueno*"; // el «usuario» de la lista que reúne el limbo de todos
constexpr const char* examplesUser = "*ejemplos*"; // y el que reúne las obras de ejemplo (FactoryStart)
Category categoryOfFile (const juce::String& path);
juce::String rootOf (Category);                                   // "" para la música
bool folderIn (Category, const juce::String& folder);             // si la carpeta es de esa clase
/** Las extensiones de cada clase (con punto). */
juce::StringArray extensionsOf (Category);

struct Rating
{
    double average = 0.0;
    int count = 0;
};

class Client
{
public:
    static constexpr const char* repoName = "msrs-biblioteca";
    static constexpr const char* folderMarker = ".carpeta";
    static constexpr const char* ratingsFile = "valoraciones.json";

    juce::String api = "https://api.github.com";
    juce::String raw = "https://raw.githubusercontent.com";
    juce::String avatars = "https://avatars.githubusercontent.com";
    juce::String token;   // vacío: solo lectura
    juce::String me;      // usuario de GitHub del token (cuando se ha comprobado)

    bool canWrite() const { return token.isNotEmpty() && me.isNotEmpty(); }
    /** De quién era cada token la última vez que GitHub lo dijo (lo guarda la ventana principal). Si ahora no se
        puede preguntar (sin wifi un momento, GitHub caído), la cuenta sigue siendo la misma: solo la quita un «no»
        de GitHub, y repetido. */
    static std::function<juce::String (const juce::String& token)>& knownLogin();
    static std::function<void (const juce::String& token, const juce::String& login)>& rememberLogin();

    /** Comprueba el token y averigua el usuario. */
    void verify (std::function<void (juce::String login, juce::String error)> done);
    /** Usuarios con biblioteca (repositorios con el tema). Siempre incluye el propio. */
    void listUsers (std::function<void (juce::StringArray, juce::String error)> done);
    /** Archivos y carpetas de un usuario (carpetas vacías: con un «.carpeta» dentro). */
    void listFiles (const juce::String& owner, std::function<void (std::vector<Entry> files, juce::StringArray folders, juce::String error)> done);
    void download (const Entry& e, const juce::File& dest, std::function<void (bool ok, juce::String error)> done);
    /** Dónde y cómo pedir un archivo (lo que usa download), para bajarlo a trozos; y su dirección
        pública (raw, sin cuenta: para pedir solo un trozo, p. ej. el final). */
    void requestFor (const Entry& e, juce::String& url, juce::StringPairArray& headers) const;
    juce::String publicUrl (const Entry& e) const;
    /** Crea el repositorio propio si no existe (con su tema y un LÉEME). */
    void ensureRepo (std::function<void (bool ok, juce::String error)> done);
    /** Sube o reemplaza (sha del que había, si lo había) un archivo en el repositorio propio. */
    void upload (const juce::String& path, const juce::MemoryBlock& data, const juce::String& sha, const juce::String& message,
                 std::function<void (bool ok, juce::String newSha, juce::String error)> done, web::Progress progress = {});
    void remove (const juce::String& path, const juce::String& sha, std::function<void (bool ok, juce::String error)> done);
    /** Un archivo pequeño (texto): el propio por la API (al día y con su sha), el de otros tal cual. */
    void readText (const juce::String& owner, const juce::String& path, std::function<void (bool found, juce::String text, juce::String sha)> done);
    /** Cambiar de sitio o quitar archivos del repositorio propio, de una vez (un solo cambio):
        change recibe la ruta de cada archivo; la cambia (renombrar, mover) o devuelve false (quitarlo). */
    void rewrite (std::function<bool (juce::String& path)> change, const juce::String& message,
                  std::function<void (bool ok, juce::String error)> done);
    /** La foto de un usuario (de GitHub). */
    void avatar (const juce::String& login, std::function<void (juce::Image)> done);
    /** Las valoraciones que ha dado un usuario («dueño/ruta» -> estrellas), y el sha de su archivo. */
    void ratingsOf (const juce::String& owner, std::function<void (std::map<juce::String, int>, juce::String sha)> done);

    static juce::String encodePath (const juce::String& path);

private:
    void verify (std::function<void (juce::String login, juce::String error)> done, int attempt);
    /** Lo que se pide a la red puede llegar con la ventana ya cerrada (y esto, borrado): cada respuesta lo mira antes.
        De cada copia, el suyo. */
    struct Alive
    {
        Alive() = default;
        Alive (const Alive&) {}
        Alive& operator= (const Alive&) { return *this; }
        std::weak_ptr<bool> watch() const { return token; }
        std::shared_ptr<bool> token = std::make_shared<bool> (true);
    } alive;
    juce::StringPairArray headers (bool json = false) const;
    static juce::String errorText (const web::Response& r);
};
/** Enlace para escuchar una obra publicada en la web del programa (se abre y, con un toque, suena):
    https://enderhugin.github.io/MIDIScoreRecordingSession/app/?obra=<dueño>/<ruta>&reproducir=1 */
juce::String shareLink (const Entry& e, bool autoplay = true);
/** La obra que pide la dirección de la web (?obra=... o ?file=...), y si hay que reproducirla. */
bool linkedWork (Entry& e, bool& autoplay);
} // namespace ss::library
