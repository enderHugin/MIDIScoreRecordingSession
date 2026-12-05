// juce_Audio_wasm.cpp
/*  Audio y MIDI de JUCE en el navegador.

    Audio: un hilo de JUCE llama a la aplicación por bloques y deja las muestras en un anillo en
    la memoria compartida de WebAssembly; un AudioWorklet las lee de ahí (sin pasar por el hilo
    principal, así no se corta aunque la interfaz esté ocupada).
    MIDI: Web MIDI (Chrome, Edge, Firefox; Safari no lo tiene).
*/

#include <emscripten.h>
#include <emscripten/threading.h>

namespace juce
{

//==============================================================================
class WebAudioIODevice final : public AudioIODevice,
                               private Thread
{
public:
    WebAudioIODevice() : AudioIODevice ("Navegador", "Web Audio"), Thread ("WebAudio") {}
    ~WebAudioIODevice() override { close(); }

    StringArray getOutputChannelNames() override        { return { "Izquierda", "Derecha" }; }
    StringArray getInputChannelNames() override         { return {}; }
    Array<double> getAvailableSampleRates() override    { return { (double) contextRate() }; }
    Array<int> getAvailableBufferSizes() override       { return { 128, 256, 512, 1024 }; }
    int getDefaultBufferSize() override                 { return 256; }

    String open (const BigInteger&, const BigInteger& outputs, double, int bufferSize) override
    {
        close();
        sampleRate = contextRate();
        blockSize = bufferSize > 0 ? bufferSize : 256;
        activeOutputs = outputs;
        activeOutputs.setRange (2, 254, false);
        if (activeOutputs.isZero())
            activeOutputs.setRange (0, 2, true);

        ring.assign ((size_t) ringFrames * 2, 0.0f);
        control[0] = control[1] = 0;
        MAIN_THREAD_EM_ASM ({ Module.juceAudioStart ($0, $1, $2, wasmMemory); }, ring.data(), ringFrames, control);
        opened = true;
        return {};
    }

    void close() override
    {
        stop();
        if (opened)
            MAIN_THREAD_EM_ASM ({ Module.juceAudioStop(); });
        opened = false;
    }

    bool isOpen() override                              { return opened; }

    void start (AudioIODeviceCallback* cb) override
    {
        if (! opened || cb == nullptr)
            return;
        stop();
        cb->audioDeviceAboutToStart (this);
        {
            const ScopedLock sl (callbackLock);
            callback = cb;
        }
        startThread (Thread::Priority::highest);
    }

    void stop() override
    {
        AudioIODeviceCallback* old = nullptr;
        {
            const ScopedLock sl (callbackLock);
            old = std::exchange (callback, nullptr);
        }
        stopThread (1000);
        if (old != nullptr)
            old->audioDeviceStopped();
    }

    bool isPlaying() override                           { return callback != nullptr; }
    String getLastError() override                      { return {}; }
    int getCurrentBufferSizeSamples() override          { return blockSize; }
    double getCurrentSampleRate() override              { return sampleRate; }
    int getCurrentBitDepth() override                   { return 32; }
    BigInteger getActiveOutputChannels() const override { return activeOutputs; }
    BigInteger getActiveInputChannels() const override  { return {}; }
    int getOutputLatencyInSamples() override            { return latencyFrames; }
    int getInputLatencyInSamples() override             { return 0; }

private:
    static int contextRate()
    {
        return MAIN_THREAD_EM_ASM_INT ({ return Module.juceAudioSampleRate(); });
    }

    void run() override
    {
        AudioBuffer<float> buffer (2, blockSize);
        while (! threadShouldExit())
        {
            const int written = control[0].load();
            const int read = control[1].load();
            if (written - read + blockSize > latencyFrames)
            {
                Thread::sleep (2);
                continue;
            }

            buffer.clear();
            {
                const ScopedLock sl (callbackLock);
                if (callback != nullptr)
                    callback->audioDeviceIOCallbackWithContext (nullptr, 0, buffer.getArrayOfWritePointers(), 2,
                                                                blockSize, {});
            }
            const float* l = buffer.getReadPointer (0);
            const float* r = buffer.getReadPointer (1);
            for (int i = 0; i < blockSize; ++i)
            {
                const auto pos = (size_t) ((written + i) & (ringFrames - 1)) * 2;
                ring[pos] = l[i];
                ring[pos + 1] = r[i];
            }
            control[0].store (written + blockSize);
        }
    }

    static constexpr int ringFrames = 16384;  // potencia de 2
    int latencyFrames = 3072;                 // ~64 ms a 48 kHz: cómodo sin cortes
    std::vector<float> ring;
    std::atomic<int32_t> control[2] {};       // [0] escritas, [1] leídas por el worklet
    double sampleRate = 48000.0;
    int blockSize = 256;
    BigInteger activeOutputs;
    bool opened = false;
    CriticalSection callbackLock;
    AudioIODeviceCallback* callback = nullptr;
};

class WebAudioIODeviceType final : public AudioIODeviceType
{
public:
    WebAudioIODeviceType() : AudioIODeviceType ("Web Audio") {}
    void scanForDevices() override {}
    StringArray getDeviceNames (bool wantInputNames) const override
    {
        return wantInputNames ? StringArray() : StringArray ("Navegador");
    }
    int getDefaultDeviceIndex (bool) const override                 { return 0; }
    int getIndexOfDevice (AudioIODevice* d, bool asInput) const override { return d != nullptr && ! asInput ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override               { return true; }
    AudioIODevice* createDevice (const String& outputName, const String&) override
    {
        return outputName.isEmpty() || outputName == "Navegador" ? new WebAudioIODevice() : nullptr;
    }
};

AudioIODeviceType* juce_createWebAudioIODeviceType() { return new WebAudioIODeviceType(); }

//==============================================================================
namespace webmidi
{
    static Array<MidiDeviceInfo> list (bool inputs)
    {
        Array<MidiDeviceInfo> result;
        auto* json = (char*) MAIN_THREAD_EM_ASM_PTR ({
            const s = JSON.stringify (Module.juceMidiDevices ($0));
            return stringToNewUTF8 (s);
        }, inputs ? 1 : 0);
        if (json == nullptr)
            return result;
        const auto v = JSON::parse (String::fromUTF8 (json));
        free (json);
        if (auto* a = v.getArray())
            for (auto& d : *a)
                result.add (MidiDeviceInfo (d["name"].toString(), d["id"].toString()));
        return result;
    }

    static std::mutex inputsLock;
    static std::map<int, std::pair<MidiInput*, MidiInputCallback*>> inputs;
    static int nextHandle = 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE void juce_wasmMidiIn (int handle, const uint8_t* data, int size, double ms)
{
    std::lock_guard<std::mutex> l (webmidi::inputsLock);
    auto it = webmidi::inputs.find (handle);
    if (it == webmidi::inputs.end() || size <= 0)
        return;
    const auto t = ms * 0.001;
    if (data[0] == 0xf0)
    {
        it->second.second->handleIncomingMidiMessage (it->second.first, MidiMessage (data, size, t));
        return;
    }
    int pos = 0;
    while (pos < size)
    {
        int used = 0;
        MidiMessage m (data + pos, size - pos, used, 0, t, false);
        if (used <= 0)
            break;
        it->second.second->handleIncomingMidiMessage (it->second.first, m);
        pos += used;
    }
}

extern "C" EMSCRIPTEN_KEEPALIVE void juce_wasmMidiDevicesChanged()
{
    MidiDeviceListConnectionBroadcaster::get().notify();
}

class MidiInput::Pimpl
{
public:
    int handle = 0;
    String id;
};

Array<MidiDeviceInfo> MidiInput::getAvailableDevices()  { return webmidi::list (true); }
MidiDeviceInfo MidiInput::getDefaultDevice()            { return getAvailableDevices().getFirst(); }

std::unique_ptr<MidiInput> MidiInput::openDevice (const String& id, MidiInputCallback* callback)
{
    for (auto& d : getAvailableDevices())
        if (d.identifier == id)
        {
            std::unique_ptr<MidiInput> in (new MidiInput (d.name, d.identifier));
            in->internal = std::make_unique<Pimpl>();
            in->internal->id = id;
            std::lock_guard<std::mutex> l (webmidi::inputsLock);
            in->internal->handle = webmidi::nextHandle++;
            webmidi::inputs[in->internal->handle] = { in.get(), callback };
            return in;
        }
    return {};
}

StringArray MidiInput::getDevices()
{
    StringArray names;
    for (auto& d : getAvailableDevices())
        names.add (d.name);
    return names;
}

int MidiInput::getDefaultDeviceIndex()  { return 0; }

std::unique_ptr<MidiInput> MidiInput::openDevice (int index, MidiInputCallback* cb)
{
    return openDevice (getAvailableDevices()[index].identifier, cb);
}

MidiInput::MidiInput (const String& deviceName, const String& deviceIdentifier)
    : deviceInfo (deviceName, deviceIdentifier) {}

MidiInput::~MidiInput()
{
    stop();
    if (internal != nullptr)
    {
        std::lock_guard<std::mutex> l (webmidi::inputsLock);
        webmidi::inputs.erase (internal->handle);
    }
}

void MidiInput::start()
{
    if (internal != nullptr)
        MAIN_THREAD_EM_ASM ({ Module.juceMidiListen (UTF8ToString ($0), $1, true); },
                            internal->id.toRawUTF8(), internal->handle);
}

void MidiInput::stop()
{
    if (internal != nullptr)
        MAIN_THREAD_EM_ASM ({ Module.juceMidiListen (UTF8ToString ($0), $1, false); },
                            internal->id.toRawUTF8(), internal->handle);
}

class MidiOutput::Pimpl
{
public:
    String id;
};

MidiOutput::~MidiOutput()  { stopBackgroundThread(); }

void MidiOutput::sendMessageNow (const MidiMessage& m)
{
    if (internal == nullptr)
        return;
    auto* copy = (uint8_t*) malloc ((size_t) m.getRawDataSize());
    memcpy (copy, m.getRawData(), (size_t) m.getRawDataSize());
    auto* id = strdup (internal->id.toRawUTF8());
    MAIN_THREAD_ASYNC_EM_ASM ({
        Module.juceMidiSend (UTF8ToString ($0), HEAPU8.slice ($1, $1 + $2));
        _free ($0); _free ($1);
    }, id, copy, m.getRawDataSize());
}

Array<MidiDeviceInfo> MidiOutput::getAvailableDevices() { return webmidi::list (false); }
MidiDeviceInfo MidiOutput::getDefaultDevice()           { return getAvailableDevices().getFirst(); }

std::unique_ptr<MidiOutput> MidiOutput::openDevice (const String& id)
{
    for (auto& d : getAvailableDevices())
        if (d.identifier == id)
        {
            std::unique_ptr<MidiOutput> out (new MidiOutput (d.name, d.identifier));
            out->internal = std::make_unique<Pimpl>();
            out->internal->id = id;
            return out;
        }
    return {};
}

StringArray MidiOutput::getDevices()
{
    StringArray names;
    for (auto& d : getAvailableDevices())
        names.add (d.name);
    return names;
}

int MidiOutput::getDefaultDeviceIndex()                 { return 0; }
std::unique_ptr<MidiOutput> MidiOutput::openDevice (int index) { return openDevice (getAvailableDevices()[index].identifier); }

MidiDeviceListConnection MidiDeviceListConnection::make (std::function<void()> cb)
{
    auto& broadcaster = MidiDeviceListConnectionBroadcaster::get();
    return { &broadcaster, broadcaster.add (std::move (cb)) };
}

} // namespace juce
