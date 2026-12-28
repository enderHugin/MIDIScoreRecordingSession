// MidiTrayUI.cpp: los aparatos MIDI en la barra de estado de MainComponent
#include "MainComponent.h"
#include "../util/AppLog.h"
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

/** Un teclado que no se dejó abrir puede estar aún arrancando, o tenerlo otro programa un momento (este mismo, cerrándose para
    actualizarse): se insiste solo. Y tras suspender el equipo, las conexiones de antes pueden estar muertas: se abren de nuevo. */
void MainComponent::keepMidiOpen()
{
    const auto now = juce::Time::currentTimeMillis();
    if (midiLastLook != 0 && now - midiLastLook > 8000) midiWakeAt = now + 2000; // (nadie ha mirado en un rato: el equipo ha estado parado)
    midiLastLook = now;
    if (midiWakeAt != 0 && now >= midiWakeAt)
    {
        midiWakeAt = 0;
        applog::write ("MIDI: el equipo ha estado parado; se abren de nuevo los teclados");
        engine.reopenMidiInputs();
        tellRefusedMidi();
    }
   #if JUCE_WASM
    // En Windows, un aparato MIDI solo lo puede tener un programa: la pestaña que no se ve lo suelta
    MAIN_THREAD_EM_ASM ({ if (Module.juceMidiRest) Module.juceMidiRest (document.hidden && ! $0); }, engine.isPlaying() || recording || stepMode ? 1 : 0);
   #endif
    if (! engine.anyMidiRefused() && midiWasRefused.isEmpty()) { midiRefusedSince = 0; return; }
    if (midiRefusedSince == 0) { midiRefusedSince = now; midiNextTry = now + 700; }
    if (now < midiNextTry) return;
    retryRefusedMidi();
    // Al principio, seguido; luego, menos. Y si preguntar cuesta (algunos controladores tardan), mucho menos
    const auto took = juce::Time::currentTimeMillis() - now;
    midiNextTry = now + (took > 80 ? 30000 : now - midiRefusedSince < 60000 ? 2000 : 5000);
}

void MainComponent::tellRefusedMidi()
{
    const auto refused = engine.refusedMidiInputs();
    if (refused.isEmpty())
    {
        toast.hideIf (refusedMidiNotice);
        refusedMidiNotice.clear();
        return;
    }
    // Los primeros segundos no se dice nada: lo normal es que se abra enseguida
    if (midiRefusedSince == 0 || juce::Time::currentTimeMillis() - midiRefusedSince < 5000) return;
    juce::StringArray names;
    for (auto& n : refused) { const auto a = midiAlias (n); names.add (txt ("«") + (a.isNotEmpty() ? a : n) + txt ("»")); }
   #if JUCE_WASM
    const auto who = txt (" (¿el de escritorio?). En cuanto lo suelte, se abre solo.");
   #else
    const auto who = txt (" (¿la web, en el navegador?). En cuanto lo suelte, se abre solo.");
   #endif
    const auto text = names.joinIntoString (", ") + (refused.size() == 1 ? txt (" no suena: lo tiene otro programa") : txt (" no suenan: los tiene otro programa")) + who;
    if (text == refusedMidiNotice) return; // (ya está dicho; si se ha cerrado el aviso, no se repite)
    toast.hideIf (refusedMidiNotice);
    applog::write ("MIDI: no se dejan abrir " + refused.joinIntoString (", "));
    refusedMidiNotice = text;
    toast.show (refusedMidiNotice, {}, nullptr, true);
}

void MainComponent::retryRefusedMidi()
{
    if (! engine.anyMidiRefused() && midiWasRefused.isEmpty()) return;
    engine.openMidiInputs();
    const auto left = engine.refusedMidiInputs();
    for (auto& n : midiWasRefused)
        if (! left.contains (n))
        {
            if (refusedMidiNotice.isNotEmpty()) // (si no se llegó a decir que no sonaba, tampoco que ya suena)
            {
                const auto a = midiAlias (n);
                midiNotice.add (a.isNotEmpty() ? a : n, true);
            }
            applog::write ("MIDI: ya se ha podido abrir " + n);
        }
    midiWasRefused = left;
    tellRefusedMidi(); // (quita el aviso, o dice los que quedan)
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
                r.aside = engine.midiInputIsOff (s.id, s.name) ? txt ("apagado") : txt ("lo tiene otro programa");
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
