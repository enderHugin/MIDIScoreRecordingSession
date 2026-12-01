// AudioEngine.h
#pragma once
#include "../model/Song.h"
#include "PluginManager.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>
#include <functional>
#include <memory>

namespace ss
{
/** Motor de audio: un instrumento (plugin VST3 o sintetizador interno) por pista,
    reproducción de la canción, nota de prueba y entrada desde teclado MIDI. */
class AudioEngine : public juce::AudioIODeviceCallback,
                    public juce::MidiInputCallback
{
public:
    explicit AudioEngine (PluginManager& plugins);
    ~AudioEngine() override;

    juce::AudioDeviceManager deviceManager;

    void initialise (const juce::XmlElement* savedState);
    void shutdown();

    // --- Pistas e instrumentos (llamar desde el hilo de mensajes) ---
    void syncTracks (const Song& song);
    void updateSequence (const Song& song);
    void useBasicSynth (uint32_t trackId);
    void loadPlugin (uint32_t trackId, const juce::PluginDescription& desc, const juce::MemoryBlock& state,
                     std::function<void (const juce::String& error)> done);
    juce::AudioProcessor* getProcessor (uint32_t trackId);
    juce::String instrumentName (uint32_t trackId) const;
    /** Rellena pluginXml y pluginState de cada pista antes de guardar. */
    void storeInstrumentStates (Song& song);

    // --- Transporte ---
    void play (int fromTick);
    void stop();
    bool isPlaying() const noexcept { return playing.load(); }
    double positionTicks() const noexcept { return position.load(); }

    // --- Teclado ---
    void setLiveTrack (uint32_t trackId, int channel);
    void previewNote (int pitch, int velocity = 90);
    float trackLevel (uint32_t trackId) const;
    float masterLevel() const noexcept { return masterPeak.load(); }
    void setMasterVolume (float v) noexcept { masterVolume.store (v); }

    /** Nota pulsada en un teclado MIDI (se llama en el hilo de mensajes). */
    std::function<void (int pitch, int velocity)> onMidiNoteOn;

private:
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
        std::vector<Event> events;
        float volume = 0.8f;
        float pan = 0.0f;
        bool audible = true;
        bool needsAllNotesOff = false;
        std::atomic<float> peak { 0.0f };
    };

    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                           float* const* outputs, int numOutputs, int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override;
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

    void prepare (juce::AudioProcessor& p);
    void replaceProcessor (uint32_t trackId, std::unique_ptr<juce::AudioProcessor> p,
                           const juce::String& name, const juce::String& descXml);
    Slot* findSlot (uint32_t trackId) const;

    PluginManager& plugins;
    juce::CriticalSection lock;
    std::vector<std::unique_ptr<Slot>> slots;

    double sampleRate = 44100.0;
    int blockSize = 512;
    double tempo = 100.0;
    double endTick = 0.0;
    double playTick = 0.0;

    std::atomic<bool> playing { false };
    std::atomic<double> position { 0.0 };
    std::atomic<uint32_t> liveTrack { 0 };
    std::atomic<int> liveChannel { 1 };
    std::atomic<float> masterVolume { 1.0f };
    std::atomic<float> masterPeak { 0.0f };

    juce::MidiMessageCollector collector;
    juce::MidiBuffer liveMidi, trackMidi;
    juce::AudioBuffer<float> scratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
} // namespace ss
