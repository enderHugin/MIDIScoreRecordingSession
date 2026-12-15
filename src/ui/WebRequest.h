// WebRequest.h
#pragma once
#include <juce_core/juce_core.h>
#include <functional>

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
void request (const juce::String& method, const juce::String& url, const juce::StringPairArray& headers,
              const juce::MemoryBlock& body, std::function<void (Response)> done);

/** El texto del portapapeles. En la web (iPad, móvil) lo pide al navegador, que puede preguntar
    («Pegar»); hay que llamarlo desde un clic. 'done' llega en el hilo de mensajes. */
void readClipboard (std::function<void (juce::String)> done);
} // namespace ss::web
