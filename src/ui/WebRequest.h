// WebRequest.h
#pragma once
#include <juce_core/juce_core.h>
#include <functional>
#include <atomic>
#include <memory>

namespace ss::web
{
/** Respuesta de una petición HTTP: status 0 = no se pudo conectar. */
struct Response
{
    int status = 0;
    juce::MemoryBlock data;
    bool ok() const noexcept { return status >= 200 && status < 300; }
    juce::String text() const { return data.toString(); }
    juce::var json() const { return juce::JSON::parse (text()); }
};

/** Una petición HTTP (GET, POST, PUT, DELETE...) a cualquier dirección, sin bloquear: 'done' llega en
    el hilo de mensajes. En la web, con fetch del navegador; en el escritorio, en un hilo aparte. */
/** progress (si se da): cuánto del cuerpo se ha enviado ya y cuánto es (para una barra al subir). */
using Progress = std::function<void (juce::int64 sent, juce::int64 total)>;
void request (const juce::String& method, const juce::String& url, const juce::StringPairArray& headers,
              const juce::MemoryBlock& body, std::function<void (Response)> done, Progress progress = {});

/** ¿Se puede hablar HTTPS? En Linux hace falta la libcurl del sistema (se busca al usarla); en lo demás, sí. */
bool httpsAvailable();

/** Una descarga que se entrega a trozos mientras llega (Escuchar en Explorar: empieza a sonar antes de
    acabar de bajar). onData: lo nuevo, y el tamaño total (-1 si no se sabe); onEnd: al acabar (status 0:
    no se pudo conectar). Ambos en el hilo de mensajes; después de cancel() ya no llega nada. */
class Download
{
public:
    std::function<void (const char* data, size_t size, juce::int64 total)> onData;
    std::function<void (int status)> onEnd;
    void cancel();
    bool cancelled() const noexcept { return stopped.load(); }
    ~Download();
private:
    friend std::shared_ptr<Download> download (const juce::String&, const juce::StringPairArray&);
    friend struct DownloadAccess;
    std::atomic<bool> stopped { false };
    int id = 0;
};
/** Empieza a bajar url (GET). Pon onData y onEnd enseguida (los avisos llegan después, por el hilo de mensajes). */
std::shared_ptr<Download> download (const juce::String& url, const juce::StringPairArray& headers);

/** El texto del portapapeles. En la web (iPad, móvil) lo pide al navegador, que puede preguntar
    («Pegar»); hay que llamarlo desde un clic. 'done' llega en el hilo de mensajes. */
void readClipboard (std::function<void (juce::String)> done);
} // namespace ss::web
