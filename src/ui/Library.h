// Library.h
#pragma once
#include "WebRequest.h"
#include <map>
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
    juce::String token;   // vacío: solo lectura
    juce::String me;      // usuario de GitHub del token (cuando se ha comprobado)

    bool canWrite() const { return token.isNotEmpty() && me.isNotEmpty(); }

    /** Comprueba el token y averigua el usuario. */
    void verify (std::function<void (juce::String login, juce::String error)> done);
    /** Usuarios con biblioteca (repositorios con el tema). Siempre incluye el propio. */
    void listUsers (std::function<void (juce::StringArray, juce::String error)> done);
    /** Archivos y carpetas de un usuario (carpetas vacías: con un «.carpeta» dentro). */
    void listFiles (const juce::String& owner, std::function<void (std::vector<Entry> files, juce::StringArray folders, juce::String error)> done);
    void download (const Entry& e, const juce::File& dest, std::function<void (bool ok, juce::String error)> done);
    /** Crea el repositorio propio si no existe (con su tema y un LÉEME). */
    void ensureRepo (std::function<void (bool ok, juce::String error)> done);
    /** Sube o reemplaza (sha del que había, si lo había) un archivo en el repositorio propio. */
    void upload (const juce::String& path, const juce::MemoryBlock& data, const juce::String& sha, const juce::String& message,
                 std::function<void (bool ok, juce::String newSha, juce::String error)> done);
    void remove (const juce::String& path, const juce::String& sha, std::function<void (bool ok, juce::String error)> done);
    /** Las valoraciones que ha dado un usuario («dueño/ruta» -> estrellas), y el sha de su archivo. */
    void ratingsOf (const juce::String& owner, std::function<void (std::map<juce::String, int>, juce::String sha)> done);

    static juce::String encodePath (const juce::String& path);

private:
    juce::StringPairArray headers (bool json = false) const;
    static juce::String errorText (const web::Response& r);
};
} // namespace ss::library
