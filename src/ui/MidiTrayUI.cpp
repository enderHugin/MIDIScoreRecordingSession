// MidiTrayUI.cpp: los aparatos MIDI en la barra de estado de MainComponent
#include "MainComponent.h"
#if JUCE_WASM
 #include <emscripten.h>
#endif

namespace ss
{
void MainComponent::setupMidiTray()
{
    addAndMakeVisible (midiBadge);
    addChildComponent (midiNotice);
    midiBadge.activity = [this] { return engine.midiActivity.in.load() + engine.midiActivity.out.load(); };
    midiBadge.onClick = [this] { showMidiDevicesMenu(); };
    midiNotice.anchor = [this] { return midiBadge.getBounds(); };
    midiNotice.onClick = [this] { showMidiDevicesMenu(); };
    updateSeenMidi (false); // (los que ya están al abrir, sin avisar)
}

/** Lo que hay ahora frente a lo que había: los nuevos se añaden y los que faltan quedan como desconectados. */
void MainComponent::updateSeenMidi (bool notify)
{
    const auto now = juce::Time::getCurrentTime().toString (false, true, false, true);
    juce::StringArray came, went; // por su nombre: un aparato con entrada y salida avisa una vez
    auto check = [&] (const juce::Array<juce::MidiDeviceInfo>& devices, bool input)
    {
        for (auto& s : seenMidi)
            if (s.input == input && s.connected
                && std::none_of (devices.begin(), devices.end(), [&] (const auto& d) { return d.identifier == s.id; }))
            {
                s.connected = false;
                s.since = now;
                went.addIfNotAlreadyThere (s.name);
            }
        for (auto& d : devices)
        {
            auto it = std::find_if (seenMidi.begin(), seenMidi.end(), [&] (const auto& s) { return s.input == input && s.id == d.identifier; });
            if (it == seenMidi.end()) // el mismo aparato en otro puerto USB: con otro identificador
                it = std::find_if (seenMidi.begin(), seenMidi.end(), [&] (const auto& s) { return s.input == input && ! s.connected && s.name == d.name; });
            if (it != seenMidi.end() && it->connected)
                continue;
            if (it == seenMidi.end())
                it = seenMidi.insert (seenMidi.end(), { d.identifier, d.name, input, true, {} });
            it->id = d.identifier;
            it->connected = true;
            it->since = notify ? now : juce::String();
            came.addIfNotAlreadyThere (d.name);
        }
    };
    check (juce::MidiInput::getAvailableDevices(), true);
    check (AudioEngine::midiOutputs(), false);
    auto shown = [this] (const juce::String& name) { const auto a = midiAlias (name); return a.isNotEmpty() ? a : name; };
    if (notify)
    {
        for (auto& n : went) if (! came.contains (n)) midiNotice.add (shown (n), false);
        for (auto& n : came) midiNotice.add (shown (n), true);
    }

    int ins = 0, outs = 0;
    for (auto& s : seenMidi)
        if (s.connected && s.id != "pantalla") ++(s.input ? ins : outs); // («pantalla»: el piano de la web, siempre está)
    midiBadge.setAnyDevice (ins + outs > 0);
    midiBadge.setTooltip (txt ("Aparatos MIDI: ") + juce::String (ins) + (ins == 1 ? txt (" entrada, ") : txt (" entradas, "))
                          + juce::String (outs) + (outs == 1 ? txt (" salida") : txt (" salidas")) + txt (". Clic para verlos y ver si les llega algo."));
}

std::vector<MidiDeviceRow> MainComponent::midiDeviceRows()
{
    std::vector<MidiDeviceRow> rows;
    for (const bool input : { true, false })
        for (auto& s : seenMidi)
        {
            if (s.input != input) continue;
            MidiDeviceRow r;
            const auto alias = midiAlias (s.name);
            r.name = alias.isNotEmpty() ? alias : s.name;
            r.input = input;
            r.connected = s.connected;
            if (! s.connected)
                r.aside = txt ("desconectado, ") + s.since;
            else if (input && ! engine.deviceManager.isMidiInputDeviceEnabled (s.id))
                r.aside = txt ("apagado");
            else if (s.since.isNotEmpty())
                r.aside = txt ("conectado, ") + s.since;
            if (input)
            {
                const auto d = engine.midiActivity.of (s.name);
                r.count = d.count;
                r.held = s.connected && d.held.any();
            }
            else
                r.count = engine.sentTo (s.id);
            rows.push_back (std::move (r));
        }
    return rows;
}

void MainComponent::showMidiDevicesMenu()
{
    auto empty = txt ("No hay ningún aparato MIDI conectado. Al enchufar uno, saldrá aquí.");
   #if JUCE_WASM
    if (EM_ASM_INT ({ return navigator.requestMIDIAccess ? 1 : 0; }) == 0)
        empty = txt ("Este navegador no deja usar aparatos MIDI (en iPad y iPhone, ninguno).");
   #endif
    juce::Component::SafePointer<MainComponent> safe (this);
    auto panel = std::make_unique<MidiDevicesPanel> ([safe] { return safe != nullptr ? safe->midiDeviceRows() : std::vector<MidiDeviceRow>(); },
                                                     empty, [safe] { if (safe != nullptr) safe->showConfig ("audio"); });
    juce::CallOutBox::launchAsynchronously (std::move (panel), midiBadge.getScreenBounds(), nullptr);
}
} // namespace ss
