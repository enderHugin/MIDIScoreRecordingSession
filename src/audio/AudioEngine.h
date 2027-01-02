// AudioEngine.h
#pragma once
#include <bitset>
#include <deque>
#include "AudioInput.h"
#include "MidiKeyboards.h"
#include "MidiWatch.h"
#include <set>
#include "../model/Song.h"
#include "PluginManager.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <memory>

namespace ss
{
/** Motor de audio: un instrumento (plugin VST3 o sintetizador interno) o un puerto MIDI por pista,
    reproducción, grabación, metrónomo, efectos de reverb/chorus y entrada desde teclado MIDI. */
class AudioEngine : public juce::AudioIODeviceCallback,
                    public juce::MidiInputCallback,
                    private juce::ChangeListener
{
public:
    explicit AudioEngine (PluginManager& plugins);
    ~AudioEngine() override;

    juce::AudioDeviceManager deviceManager;
    /** Abre la entrada de audio (micrófono, línea...) para grabar; devuelve el error o vacío. */
    juce::String enableAudioInput (double& sampleRate);
    void disableAudioInput();
    juce::String recordInputName;                  // la entrada elegida para grabar (vacío: la de Windows)
private:
    /** La entrada para grabar, aparte de la salida (cada una a su frecuencia). */
    struct RecordCallback : juce::AudioIODeviceCallback
    {
        void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                               const juce::AudioIODeviceCallbackContext&) override
        {
            audioinput::feed (in, numIn, n);
            for (int ch = 0; ch < numOut; ++ch)
                if (out[ch] != nullptr) juce::FloatVectorOperations::clear (out[ch], n);
        }
        void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
        void audioDeviceStopped() override {}
    } recordCallback;
    std::unique_ptr<juce::AudioIODevice> recordDevice;
public:

    /** Si no hay salida de audio (la guardada no está: otro aparato, una interfaz desconectada), elige
        una sola, la de menos latencia que se pueda abrir (ASIO, Windows Audio de baja latencia, Windows
        Audio, DirectSound...). Devuelve si hay salida; en chosen, cuál se eligió (vacío si ya había). */
    bool ensureOutputDevice (juce::String& chosen);
    /** midiOff: los teclados apagados a propósito (por su identificador). Los demás que haya se abren todos. */
    void initialise (const juce::XmlElement* savedState, const juce::StringArray& midiOff = {});
    void shutdown();

    // --- Pistas e instrumentos (llamar desde el hilo de mensajes) ---
    /** keepRemoved: las que ya no están se guardan con su instrumento y sus efectos, por si vuelven (deshacer). */
    void syncTracks (const Song& song, bool keepRemoved = false);
    void forgetRemoved() { attic.clear(); } // (se abre otra obra: los números de sus pistas son de otras)
    void updateSequence (const Song& song);
    void useBasicSynth (uint32_t trackId);
    void loadPlugin (uint32_t trackId, const juce::PluginDescription& desc, const juce::MemoryBlock& state,
                     std::function<void (const juce::String& error)> done);
    juce::AudioProcessor* getProcessor (uint32_t trackId);
    juce::String instrumentName (uint32_t trackId) const;
    bool hasPlugin (uint32_t trackId) const;
    // --- Efectos de inserción (plugins de efecto después del instrumento, hasta 4 por pista) ---
    /** Aviso al empezar (true) y al terminar (false) la carga de un plugin, para saber cuál fue si el programa se cierra. */
    std::function<void (const juce::String& pluginName, bool starting)> onPluginLoad;
    /** Cómo va la carga: cuál toca, cuántos van y cuántos son. Al acabar todos, con el nombre vacío. */
    std::function<void (const juce::String& pluginName, int done, int total)> onPluginProgress;
    /** Se abre otra obra: los plugins de la anterior que aún esperaban ya no se cargan. */
    void forgetPendingPlugins();
    bool isLoadingPlugins() const noexcept { return creatingPlugin; }
    /** ¿Lleva algún plugin (de fuera del programa), de instrumento o de efecto? */
    bool hasPlugins (uint32_t trackId) const;

    /** El «id de pista» del master, para sus efectos de inserción (loadInsert, removeInsert...). */
    static constexpr uint32_t masterId = 0xfffffff0u;
    /** Quita todos los efectos del master (al abrir otra obra). */
    void clearMasterInserts();
    void loadInsert (uint32_t trackId, int slot, const juce::PluginDescription& desc, const juce::MemoryBlock& state,
                     bool bypass, std::function<void (const juce::String& error)> done);
    void removeInsert (uint32_t trackId, int slot);
    void setInsertBypass (uint32_t trackId, int slot, bool bypass);
    juce::AudioProcessor* getInsert (uint32_t trackId, int slot);
    juce::String insertName (uint32_t trackId, int slot) const;
    bool insertBypassed (uint32_t trackId, int slot) const;
    int numActiveInserts (uint32_t trackId) const;

    /** Rellena pluginXml, pluginState e inserts de cada pista antes de guardar. */
    void storeInstrumentStates (Song& song);
    /** Solo qué instrumento y qué efectos hay en cada pista (sin su estado: rápido). */
    void storeInstrumentIdentities (Song& song) const;
    /** Solo los sonidos del sintetizador interno (leerlos es instantáneo, se puede mientras suena);
        lo de los plugins se deja como venga en `song`. */
    void storeInternalSynthPatches (Song& song);
    /** Se ha enchufado o desenchufado algo MIDI (ya abierto o soltado lo que tocaba). Hilo de mensajes. */
    std::function<void()> onMidiDevicesChanged;
    /** Se ha apagado o encendido un teclado a propósito (en Configuración): los apagados. */
    std::function<void (const juce::StringArray&)> onMidiInputsOff;
    /** Los teclados que hay, cada uno con su nombre de siempre (los de JUCE cambian al enchufar otro igual). */
    juce::Array<juce::MidiDeviceInfo> midiInputDevices() const;
    /** Los nombres de los teclados y cuáles son el mismo. Se guarda en este equipo. */
    mutable MidiKeyboards keyboards;
    /** Los aparatos de las pistas de la obra, los de este equipo (MidiKeyboards::settle). */
    bool settleMidi (Song& song) const { return keyboards.settle (song, midiOutputs()); }
    /** Ha cambiado: hay que guardarlo y repartir otra vez los teclados. Hilo de mensajes. */
    std::function<void()> onKeyboardsChanged;
    /** La pista de ese teclado (0: ninguna, toca la elegida) y si la elegida lo admite (no, si tiene los suyos). */
    juce::uint32 trackOfInput (const juce::String& device) const;
    bool onlyOwnInputs (juce::uint32 trackId) const;
    /** La transposición de cada teclado, en semitonos (por su nombre; los que no están, ninguna). */
    void setInputShifts (std::map<juce::String, int> semitones);
    int inputShiftOf (const juce::String& device) const;
    /** Lo que se transpone lo que llega de ese teclado a esa pista: lo del teclado más lo de la pista (Track::inputOctaves);
        en percusión, nada. */
    int inputShift (const juce::String& device, juce::uint32 trackId) const;
    /** Llega algo de un teclado (por su nombre). Cualquier hilo. */
    void midiArrived (const juce::String& port, const juce::MidiMessage&, double ms);
    /** Abre los teclados que hay y no están abiertos ni apagados a propósito. true si se ha abierto alguno. */
    bool openMidiInputs();
    /** Los que no se han dejado abrir (en Windows, cada uno solo lo puede tener un programa): sus nombres. */
    juce::StringArray refusedMidiInputs() const;
    /** ¿Alguna no se dejó abrir la última vez? (sin preguntar por los aparatos: se mira a menudo) */
    bool anyMidiRefused() const;
    /** Cierra todas y las vuelve a abrir, también las que parecen abiertas (tras suspender el equipo pueden estar muertas).
        alsoOff: y las apagadas a propósito. */
    void reopenMidiInputs (bool alsoOff = false);
    /** Pide a un plugin que trabaje en estéreo (algunos se abren en mono aunque puedan). Con lo que no pueda, se queda. */
    static void askForStereo (juce::AudioProcessor&);
    /** Pasa un sonido por un efecto. monoIn: el efecto solo oye un canal, y se le da la mezcla de los dos (antes, solo el
        izquierdo); monoOut: lo que saca va a los dos (antes, el derecho se quedaba sin efecto). channels: cuántos trae
        el sonido, y cuántos quedan. */
    static void runInsert (juce::AudioProcessor&, bool monoIn, bool monoOut, juce::AudioBuffer<float>& scratch, int& channels, int numSamples, juce::MidiBuffer&);
    /** Cómo entra y sale un efecto puesto (1 = mono); 0, 0 si no hay. */
    std::pair<int, int> insertChannels (uint32_t trackId, int slotIndex) const;
    bool midiInputIsOff (const juce::String& identifier, const juce::String& name) const
    {
        // (en Linux el identificador es un número que puede acabar siendo de otro aparato)
        const auto it = midiInputsOff.find (identifier);
        return it != midiInputsOff.end() && (it->second.isEmpty() || it->second == name);
    }
    static juce::Array<juce::MidiDeviceInfo> midiOutputs()
    {
        auto devices = juce::MidiOutput::getAvailableDevices();
        devices.removeIf ([] (const juce::MidiDeviceInfo& d) { return ! MidiWatch::isPresent (d.identifier); }); // (Windows sigue dando los que se han ido)
        return devices;
    }

    // --- Transporte ---
    void play (int fromTick, int leadInTicks = 0);
    /** Seguir exactamente desde una posición de la interpretación (con las repeticiones desarrolladas). */
    void playFromPerf (double perfTick);
    /** Bucle (en ticks de la partitura): al llegar al final vuelve al principio. end <= start = sin bucle.
        Va aparte de las repeticiones de la partitura. */
    void setLoop (int scoreStart, int scoreEnd);
    bool isLooping() const noexcept { return loopEndPerf.load() > loopStartPerf.load(); }
    int loopStart() const noexcept { return loopScoreStart; }
    int loopEnd() const noexcept { return loopScoreEnd; }
    void stop();
    /** "MIDI Reset" (Ctrl+F1): apaga todas las notas y reenvía la configuración de cada pista. */
    void midiReset();
    bool isPlaying() const noexcept { return playing.load(); }
    /** Posición en la partitura (con repeticiones, el mismo compás se toca más de una vez). */
    double positionTicks() const { return scoreTickFor (position.load()); }
    /** Dónde iba hace «seconds» (y si sonaba): para el cursor cuando el sonido sale por la tele, que va
        retrasada. Guarda los últimos segundos (unos 8192 bloques). */
    double delayedPosition (double seconds, bool& wasPlaying) const;
    double scoreTickFor (double perfTick) const;
    double perfTickFor (int scoreTick) const;
    void setTempoScale (double scale) noexcept { tempoScale.store (juce::jlimit (0.25, 4.0, scale)); }
    double getTempoScale() const noexcept { return tempoScale.load(); }

    // --- Opciones ---
    void setMetronome (bool on) noexcept { metronome.store (on); }
    /** Cómo suena: 0 clic, 1 madera, 2 suave; volumen 0..1.5; acento en el primer tiempo. */
    void setMetronomeSound (int sound, float volume, bool accent) noexcept
    {
        metronomeSound.store (sound);
        metronomeVolume.store (volume);
        metronomeAccent.store (accent);
    }
    void setMidiThru (bool on) noexcept { midiThru.store (on); }
    void setOwnInstrumentOnChannel1 (bool on) noexcept { ownInstrumentOnChannel1.store (on); }
    /** El canal por el que suena la pista: el 1 si tiene su propio instrumento (con la opción), si no el suyo. */
    int channelFor (const Track& t) const noexcept
    {
        // El 10 se respeta: es el de percusión en General MIDI (un plugin GM lo necesita así)
        return ownInstrumentOnChannel1.load() && ! t.usesMidiOutput() && t.channel != 10 ? 1 : juce::jlimit (1, 16, t.channel);
    }
    void setMasterVolume (float v) noexcept { masterVolume.store (v); }
    void setMasterEffects (float reverbLevel, float chorusLevel) noexcept
    {
        masterReverb.store (reverbLevel);
        masterChorus.store (chorusLevel);
    }

    // --- Teclado ---
    void setLiveTrack (uint32_t trackId, int channel);
    void previewNote (int pitch, int velocity = 90);
    float trackLevel (uint32_t trackId) const;
    float masterLevel() const noexcept { return masterPeak.load(); }

    /** Mensajes de un teclado MIDI, con la posición de la canción en ese momento y el nombre del
        dispositivo del que llegan (se llama en el hilo de mensajes). */
    std::function<void (const juce::MidiMessage& message, double tick, const juce::String& device)> onMidiInput;

    /** Lo que llega por las entradas MIDI y lo que sale por los puertos MIDI (para los pilotos In/Out y el
        monitor de Dispositivos): cuántos mensajes, el último que llegó (estado, dato 1, dato 2) y de dónde.
        «Señal de vida» (active sensing, 0xFE) y reloj (0xF8) se cuentan aparte: no son notas, pero dicen
        que la conexión funciona. */
    struct MidiActivity
    {
        std::atomic<int> in { 0 }, out { 0 }, alive { 0 };
        std::atomic<juce::uint32> last { 0 };
        juce::SpinLock nameLock;
        juce::String lastFrom;
        juce::String from() { const juce::SpinLock::ScopedLockType sl (nameLock); return lastFrom; }
        /** Lo de cada entrada, por su nombre (sus pilotos): cuánto ha llegado y qué teclas siguen apretadas. */
        struct Device { int count = 0; std::bitset<128> held; };
        std::map<juce::String, Device> devices;
        Device of (const juce::String& name)
        {
            const juce::SpinLock::ScopedLockType sl (nameLock);
            const auto it = devices.find (name);
            return it != devices.end() ? it->second : Device();
        }
    };
    MidiActivity midiActivity;
    /** Cuántos mensajes han salido por ese puerto MIDI. Hilo de mensajes. */
    int sentTo (const juce::String& outputIdentifier) const
    {
        const auto it = outputCounts.find (outputIdentifier);
        return it != outputCounts.end() ? it->second->load() : 0;
    }

    // --- Exportar audio (sin tiempo real) ---
    /** Cuántas pistas suenan por un puerto MIDI (no se pueden grabar a un archivo). */
    int tracksOnMidiPorts() const;
    /** Prepara la interpretación fuera de tiempo real, desde el principio. Hilo de mensajes. */
    void beginOfflineRender (double rate, int block = 512);
    bool isRenderingOffline() const noexcept { return offline; }
    /** Calcula el siguiente bloque (left/right de 'block' muestras). Devuelve las muestras válidas,
        0 cuando ya terminó (tras el final, deja sonar las colas hasta que hay silencio). */
    int renderOfflineBlock (float* left, float* right);
    /** Progreso de 0 a 1 de la interpretación fuera de tiempo real. */
    double offlineProgress() const;
    /** Posición de la interpretación (ticks de reproducción, con las repeticiones desarrolladas). */
    double perfPositionTicks() const noexcept { return position.load(); }

    // --- Sonido grabado de la obra (el de quien la hizo) ---
    /** Listo para sonar: las muestras ya a la frecuencia de la tarjeta. */
    struct RenderPlayback
    {
        std::shared_ptr<const RenderedSound> source;
        std::vector<int16_t> frames;     // estéreo intercalado
        double rate = 48000.0;           // frecuencia de frames (la de la tarjeta al prepararlo)
        float level = 1.0f;              // devuelve lo que se bajó al grabarlo
        /** Mientras se baja (Escuchar en Explorar): cuántas muestras de frames hay ya (el resto, aún en
            camino, calla). -1: todas. */
        std::atomic<juce::int64> ready { -1 };
        juce::int64 framesReady() const noexcept
        {
            const auto n = ready.load (std::memory_order_acquire);
            const auto all = (juce::int64) (frames.size() / 2);
            return n < 0 ? all : juce::jmin (n, all);
        }
        /** Muestra de frames para un tick de reproducción. */
        double frameAt (double tick) const noexcept
        {
            return source->sampleAt (tick) * rate / source->sampleRate;
        }
        /** Al revés: el tick de reproducción en esa muestra de frames (entre marcas, en línea recta). */
        double tickAtFrame (double frame) const noexcept
        {
            const auto& t = source->ticks;
            if (t.size() < 2) return t.empty() ? 0.0 : t.front();
            const double idx = frame * source->sampleRate / rate / source->block;
            const auto i = (std::ptrdiff_t) std::floor (idx);
            if (i < 0) return t[0] + idx * (t[1] - t[0]);
            if ((size_t) i + 1 >= t.size()) return t.back() + (idx - (double) (t.size() - 1)) * (t.back() - t[t.size() - 2]);
            return t[(size_t) i] + (idx - (double) i) * (t[(size_t) i + 1] - t[(size_t) i]);
        }
    };
    /** Que suene lo grabado (sus pistas callan aquí; las demás suenan encima). nullptr = no. */
    void setRenderPlayback (std::shared_ptr<const RenderPlayback>);
    bool usingRenderPlayback() const noexcept { return renderInUse.load(); }
    double currentSampleRate() const noexcept { return sampleRate; }
    /** Vuelve a la tarjeta de sonido. Hilo de mensajes. */
    void endOfflineRender();

private:
    // Teclados MIDI que aparecen con el programa abierto (o, en el navegador, cuando se da permiso)
    std::set<juce::String> connectedMidiInputs, connectedMidiOutputs;
    std::set<juce::String> midiInputsOpen;                // abiertos ahora
    std::map<juce::String, juce::String> midiInputsOff;   // apagados a propósito: identificador y nombre
    bool midiRefused = false;
    void tellMidiInputsOff();
    bool midiInputWorks (const juce::String& identifier) const;
    juce::MidiDeviceListConnection midiListConnection;
    std::unique_ptr<MidiWatch> midiWatch; // (en Windows, lo que se desenchufa: midiListConnection no se entera si está abierto)
    void dropUnpluggedMidi();
    void restartMidi();
    std::shared_ptr<int> midiRestart = std::make_shared<int> (0); // (para lo que se deja para un poco después)
    void changeListenerCallback (juce::ChangeBroadcaster*) override; // en Configuración se ha tocado algo
    void midiDevicesChanged();

    struct Event
    {
        double tick;
        juce::MidiMessage message;
    };

    struct Slot
    {
        uint32_t trackId = 0;
        std::unique_ptr<juce::AudioProcessor> processor;
        juce::String name;
        juce::String descriptionXml; // vacío = sintetizador interno
        juce::MidiOutput* output = nullptr; // si no es nulo, la pista suena por un puerto MIDI
        std::atomic<int>* outputCount = nullptr; // lo que ha salido por ese puerto (su piloto)
        std::vector<Event> events;
        std::vector<juce::MidiMessage> setup; // programa, volumen, pan, efectos
        bool setupPending = true;
        int channel = 1;
        float volume = 0.8f;
        float pan = 0.0f;
        float reverbSend = 0.3f;
        float chorusSend = 0.0f;
        bool audible = true;
        bool covered = false;   // suena en lo grabado: aquí no se toca
        juce::uint32 inputLanes = 0; // con sus propios teclados (Track::midiInputs): sus carriles en inputLanes (bits)
        bool needsAllNotesOff = false;
        bool writtenSilent = false; // en la última vuelta, lo escrito iba callado (mute, o solo en otra) sin bajarle el volumen
        std::atomic<float> peak { 0.0f };

        struct Insert
        {
            std::unique_ptr<juce::AudioProcessor> processor;
            juce::String name, descriptionXml;
            bool bypass = false;
            bool monoIn = false, monoOut = false; // no admite estéreo a la entrada / a la salida
        };
        std::array<Insert, Track::numInserts> inserts;
    };

    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                           float* const* outputs, int numOutputs, int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void audioDeviceError (const juce::String& message) override;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

    void prepare (juce::AudioProcessor& p);
    void prepareEffects();
    void replaceProcessor (uint32_t trackId, std::unique_ptr<juce::AudioProcessor> p,
                           const juce::String& name, const juce::String& descXml);
    Slot* findSlot (uint32_t trackId) const;
    juce::MidiOutput* openOutput (const juce::String& identifier);
    void processBlock (float* const* outputs, int numOutputs, int numSamples);
    void prepareAll();
    void renderMetronome (float* const* outputs, int numOutputs, int numSamples, double startTick);

    PluginManager& plugins;
    // Un plugin se crea en el hilo de la ventana (así lo piden), y puede tardar segundos: de uno en uno, dejando que la
    // ventana se dibuje entre uno y otro
    using PluginReady = std::function<void (std::unique_ptr<juce::AudioPluginInstance>, const juce::String& error)>;
    struct PendingPlugin { juce::PluginDescription desc; PluginReady ready; };
    std::deque<PendingPlugin> pluginQueue;
    int pluginsDone = 0, pluginsTotal = 0;
    bool creatingPlugin = false;
    std::shared_ptr<int> pluginBatch = std::make_shared<int> (0); // cambia al olvidar los pendientes
    void createPlugin (const juce::PluginDescription&, PluginReady);
    void nextPlugin();
    juce::CriticalSection lock;
    std::vector<std::unique_ptr<Slot>> slots;
    std::map<uint32_t, std::unique_ptr<Slot>> attic; // pistas quitadas, por si vuelven
    std::unique_ptr<Slot> masterSlot; // solo sus efectos de inserción (sobre toda la mezcla)
    void processMasterInserts (float* const* outputs, int numOutputs, int numSamples);
    std::map<juce::String, std::unique_ptr<juce::MidiOutput>> openOutputs;
    std::map<juce::String, std::unique_ptr<std::atomic<int>>> outputCounts; // no se borran: los usa el hilo de audio

    double sampleRate = 44100.0;
    int blockSize = 512;
    double tempo = 100.0;
    /** El mapa de tempo en ticks de la interpretación (con las repeticiones desarrolladas): desde cada
        tick, esas negras por minuto. Nunca vacío al tocar. */
    std::vector<std::pair<double, double>> perfTempo;
    double bpmAtPerf (double perfTick) const noexcept;
    double nextTempoChangeAfter (double perfTick) const noexcept;
    double ticksPerSampleAt (double perfTick) const noexcept;
    /** Dónde se llega desde perfTick tras esas muestras (cruzando los cambios de tempo). */
    double advanceTicks (double perfTick, double samples) const noexcept;
    /** Muestras de a hasta b (b >= a). */
    double samplesBetween (double a, double b) const noexcept;
    double endTick = 0.0;
    int loopScoreStart = 0, loopScoreEnd = 0;
    std::atomic<double> loopStartPerf { 0.0 }, loopEndPerf { 0.0 };
    void updateLoopPerf();
    std::vector<PlaySegment> playSegments;
    mutable juce::SpinLock segmentLock;
    double playTick = 0.0;
    int ticksPerBeat = kPPQ;
    int ticksPerMeasure = kPPQ * 4;
    std::vector<std::pair<double, bool>> clicks; // metrónomo: (tick de interpretación, tiempo fuerte)

    std::atomic<bool> playing { false };
    std::shared_ptr<const RenderPlayback> renderPlay;
    std::atomic<bool> renderInUse { false };
    double renderPos = -1.0e18;
    void mixRender (float* const* outputs, int numOutputs, int numSamples, double startTick);
    bool offline = false;
    bool offlineMetronome = false;
    double offlineSavedRate = 44100.0;
    int offlineSavedBlock = 512;
    double offlineEnd = 0.0;
    int offlineSilentSamples = 0;
    juce::int64 offlineTailSamples = 0;

    std::atomic<double> position { 0.0 };
    struct HistoryEntry
    {
        std::atomic<juce::int64> frame { 0 };
        std::atomic<double> perf { 0.0 };
        std::atomic<bool> playing { false };
    };
    std::array<HistoryEntry, 8192> history;
    std::atomic<int> historyWrite { 0 };
    std::atomic<juce::int64> deviceFrames { 0 };
    std::atomic<double> tempoScale { 1.0 };
    std::atomic<bool> metronome { false };
    std::atomic<int> metronomeSound { 0 };
    std::atomic<float> metronomeVolume { 1.0f };
    std::atomic<bool> metronomeAccent { true };
    double clickDecay = 0.9985;
    std::atomic<bool> ownInstrumentOnChannel1 { true };
    std::atomic<bool> midiThru { true };
    std::atomic<uint32_t> liveTrack { 0 };
    std::atomic<int> liveChannel { 1 };
    std::atomic<float> masterVolume { 1.0f };
    std::atomic<float> masterReverb { 1.0f };
    std::atomic<float> masterChorus { 1.0f };
    std::atomic<float> masterPeak { 0.0f };

    // Metrónomo
    double clickPhase = 0.0, clickFrequency = 1000.0, clickEnvelope = 0.0;

    juce::MidiMessageCollector collector;
    juce::MidiBuffer liveMidi, trackMidi, fxMidi;
    /** Las pistas con sus propios teclados (Track::midiInputs): lo que llega de ellos va a su pista (un carril por
        pista), a la vez que las demás; el resto, a la pista elegida (collector), salvo que tenga los suyos. */
    static constexpr int maxInputLanes = 16;
    struct InputLane
    {
        juce::MidiMessageCollector collector;
        juce::MidiBuffer midi;
    };
    std::array<InputLane, maxInputLanes> inputLanes;
    mutable juce::SpinLock laneLock;
    struct InputRoute { juce::String device; juce::uint32 track = 0; int lane = -1; bool operator== (const InputRoute& o) const { return device == o.device && track == o.track && lane == o.lane; } };
    std::vector<InputRoute> inputRoutes;        // (con laneLock) de quién es cada teclado
    std::vector<juce::uint32> ownInputTracks;   // (con laneLock) las que solo suenan con los suyos
    // (con laneLock) la transposición de lo que se toca: por teclado y por pista (las de percusión, no están)
    std::map<juce::String, int> deviceShifts;
    std::map<juce::uint32, int> trackShifts;
    int shiftFor (const juce::String& device, juce::uint32 trackId) const;
    /** Las teclas apretadas, por teclado y canal * 128 + tecla: la nota que suena (-1, ninguna: se salía). Al soltar, esa,
        aunque la transposición haya cambiado entretanto. */
    std::map<juce::String, std::map<int, int>> soundingAs;
    juce::AudioBuffer<float> scratch, reverbBus, chorusBus;
    juce::Reverb reverb;
    juce::dsp::Chorus<float> chorus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace ss
