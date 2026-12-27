// SoundFontUI.cpp
// Un SF2 por pista: elegirlo, importarlo, ponerlo en las demás; y los sonidos que van dentro del archivo de la obra.
#include "MainComponent.h"
#include "../audio/BasicSynth.h"
#include "../util/ReadFile.h"

namespace ss
{
namespace
{
SynthPatch patchOf (const AudioEngine& engine, uint32_t trackId, bool& found)
{
    auto* synth = dynamic_cast<BasicSynth*> (const_cast<AudioEngine&> (engine).getProcessor (trackId));
    found = synth != nullptr;
    return synth != nullptr ? synth->getPatch() : SynthPatch();
}

/** «1», «1 y 3», «1, 2 y 3». */
juce::String listed (const juce::StringArray& items)
{
    if (items.size() < 2) return items.joinIntoString ({});
    auto first = items;
    first.remove (first.size() - 1);
    return first.joinIntoString (", ") + txt (" y ") + items[items.size() - 1];
}

/** Los números de instrumento que pide una pista: el suyo y los de sus cambios. */
std::set<int> programsOf (const Track& t)
{
    std::set<int> out { juce::jlimit (0, 127, t.program) };
    for (auto& e : t.events)
        if (e.type == MidiEvent::Type::ProgramChange) out.insert (juce::jlimit (0, 127, e.data1));
    return out;
}
} // namespace

soundfonts::Ref MainComponent::trackSoundFont (uint32_t trackId) const
{
    bool found = false;
    return soundfonts::refOf (patchOf (engine, trackId, found));
}

std::vector<gmmap::SoundFontPreset> MainComponent::soundFontPresetsOf (uint32_t trackId, bool drums) const
{
    if (const auto ref = trackSoundFont (trackId); soundfonts::fileOf (ref) != juce::File())
    {
        const auto font = soundfonts::loaded (ref);
        return font != nullptr ? font->presets (drums) : std::vector<gmmap::SoundFontPreset>(); // (abriéndose: los nombres del estándar)
    }
    return gmmap::soundFontPresets (drums);
}

juce::String MainComponent::soundFontPresetNameOf (uint32_t trackId, int program, bool drums) const
{
    for (auto& p : soundFontPresetsOf (trackId, drums))
        if (p.program == program) return p.name.isNotEmpty() ? p.name : juce::String (program + 1);
    return {};
}

juce::String MainComponent::soundFontFileNameOf (uint32_t trackId) const
{
    const auto ref = trackSoundFont (trackId);
    return soundfonts::fileOf (ref) != juce::File() ? ref.name : gmmap::soundFontFile().getFileName();
}

juce::String MainComponent::soundFontStatusOf (uint32_t trackId) const
{
    const auto ref = trackSoundFont (trackId);
    if (ref.empty()) return soundFontStatus();
    if (soundfonts::loading (ref)) return txt ("Abriendo ") + ref.name + "...";
    if (soundfonts::fileOf (ref) == juce::File())
        return txt ("«") + ref.name + txt ("» no está en este equipo. Mientras tanto, suena con el de Configuración: ") + gmmap::soundFontFile().getFileName() + ".";
    return {};
}

void MainComponent::chooseTrackSoundFont (uint32_t trackId)
{
    const auto now = trackSoundFont (trackId);
    const auto items = std::make_shared<std::vector<soundfonts::Item>> (soundfonts::list());
    std::set<juce::String> inUse;
    for (auto& t : project.song.tracks) inUse.insert (trackSoundFont (t.id).id);

    juce::PopupMenu m;
    m.addSectionHeader (txt ("El SF2 de esta pista"));
    m.addItem (1, txt ("El de Configuración (") + gmmap::soundFontFile().getFileName() + ")", true, now.empty());
    for (size_t i = 0; i < items->size(); ++i)
        m.addItem (100 + (int) i, (*items)[i].ref.name + "  (" + juce::File::descriptionOfSizeInBytes ((*items)[i].size).replaceCharacter ('.', ',') + ")", true, (*items)[i].ref.id == now.id);
    if (! now.empty() && ! soundfonts::isWhole (now))
        m.addItem (-1, now.name + (soundfonts::fileOf (now) != juce::File() ? txt ("  (lo que trae la obra)") : txt ("  (no está en este equipo)")), false, true);
    m.addSeparator();
    m.addItem (2, txt ("Importar otro (.sf2)..."));
    if (! items->empty())
    {
        juce::PopupMenu remove;
        for (size_t i = 0; i < items->size(); ++i)
        {
            const bool used = inUse.count ((*items)[i].ref.id) > 0;
            remove.addItem (1000 + (int) i, (*items)[i].ref.name + (used ? txt ("  (lo usa esta obra)") : juce::String()), ! used);
        }
        m.addSubMenu (txt ("Quitar uno de este equipo"), remove);
    }
    m.addSeparator();
    m.addItem (3, txt ("Cambiar el de Configuración..."));
    juce::Component::SafePointer<MainComponent> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, trackId, items] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r == 1) safe->setTrackSoundFont ({ trackId }, {});
        else if (r == 2) safe->importTrackSoundFont ({ trackId });
        else if (r == 3) safe->showConfig ("sonidos");
        else if (r >= 1000)
        {
            const auto item = (*items)[(size_t) (r - 1000)];
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Quitar un SF2"),
                txt ("¿Quitar «") + item.ref.name + txt ("» de la carpeta del programa? Las obras que lo usen sonarán con el de Configuración, salvo que lo lleven dentro. ")
                    + txt ("Tu archivo original no se toca."),
                txt ("Quitar"), txt ("Cancelar"), safe.getComponent(),
                juce::ModalCallbackFunction::create ([item] (int yes) { if (yes == 1) soundfonts::remove (item.ref); }));
        }
        else safe->setTrackSoundFont ({ trackId }, (*items)[(size_t) (r - 100)].ref);
    });
}

void MainComponent::importTrackSoundFont (std::vector<uint32_t> trackIds)
{
    chooser = std::make_unique<juce::FileChooser> (txt ("Importar un SF2 para la pista"), juce::File(), "*.sf2");
    juce::Component::SafePointer<MainComponent> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, trackIds] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (safe == nullptr || ! f.existsAsFile()) return;
        safe->statusNotice = txt ("Importando ") + f.getFileName() + "...";
        safe->statusNoticeUntil = juce::Time::getMillisecondCounter() + 60000;
        safe->updateStatus();
        soundfonts::import (f, [safe, trackIds] (juce::String error, soundfonts::Ref ref)
        {
            if (safe == nullptr) return;
            safe->statusNoticeUntil = 0;
            safe->updateStatus();
            if (error.isNotEmpty()) { safe->showError (txt ("SF2 de la pista"), error); return; }
            safe->setTrackSoundFont (trackIds, ref);
        });
    });
}

void MainComponent::setTrackSoundFont (const std::vector<uint32_t>& trackIds, const soundfonts::Ref& ref, bool again)
{
    if (soundfonts::fileOf (ref) != juce::File() && soundfonts::loaded (ref) == nullptr && ! again)
    {
        soundfonts::whenReady (ref, [safe = juce::Component::SafePointer<MainComponent> (this), trackIds, ref] { if (safe != nullptr) safe->setTrackSoundFont (trackIds, ref, true); });
        return;
    }
    project.checkpoint();
    const auto font = soundfonts::loaded (ref);
    for (auto id : trackIds)
    {
        const int index = project.song.indexOfTrack (id);
        if (index < 0) continue;
        auto& t = project.song.tracks[(size_t) index];
        auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (id));
        if (synth == nullptr || t.usesMidiOutput())
        {
            loadInstrument (id, nullptr);
            synth = dynamic_cast<BasicSynth*> (engine.getProcessor (id));
        }
        if (synth == nullptr) continue;
        auto patch = SynthPatch::generalMidiPatch (true);
        if (const auto before = synth->getPatch(); before.generalMidi) patch.own = before.own;
        soundfonts::putRef (patch, ref);
        // Si no trae el número que tenía la pista, el primero que haya: el nombre que se lea es lo que suena
        if (font != nullptr && trackIds.size() == 1) // (en varias a la vez, cada una sigue con su número)
        {
            const auto& presets = font->presets (t.channel == 10);
            if (! presets.empty() && std::none_of (presets.begin(), presets.end(), [&] (const auto& p) { return p.program == juce::jmax (0, t.program); }))
                t.program = presets.front().program;
        }
        synth->setPatch (patch);
        synth->setGmProgram (juce::jmax (0, t.program));
        soundTouched (id);
    }
    if (ref.empty()) prepareSoundFont();
    project.dirty = true;
    project.notifyChanged();
    if (trackWindow != nullptr) trackWindow->soundsChanged();
}

std::vector<uint32_t> MainComponent::otherGeneralMidiTracks (uint32_t trackId) const
{
    std::vector<uint32_t> out;
    for (auto& t : project.song.tracks)
    {
        if (t.id == trackId || t.usesMidiOutput()) continue;
        bool found = false;
        if (patchOf (engine, t.id, found).generalMidi && found) out.push_back (t.id);
    }
    return out;
}

void MainComponent::spreadSoundFont (uint32_t trackId, bool sure)
{
    // Cada una sigue con su número de instrumento: solo cambia de qué SF2 sale
    const auto ref = trackSoundFont (trackId);
    const auto others = otherGeneralMidiTracks (trackId);
    if (others.empty()) return;
    const auto file = soundFontFileNameOf (trackId);
    const auto where = others.size() == 1 ? txt ("la otra pista General MIDI") : txt ("las otras ") + juce::String (others.size()) + txt (" pistas General MIDI");
    if (! sure)
    {
        // Si alguna pide un instrumento que ese SF2 no trae, se pregunta antes
        int lacking = 0;
        for (auto id : others)
            if (const auto* t = project.song.findTrack (id))
                lacking += ! soundFontPresetsOf (trackId, t->channel == 10).empty() && soundFontPresetNameOf (trackId, juce::jmax (0, t->program), t->channel == 10).isEmpty() ? 1 : 0;
        if (lacking > 0)
        {
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, txt ("Aplicar a las otras pistas"),
                txt ("¿Poner «") + file + txt ("» en ") + where + txt ("?\n\nCada una sigue con su número de instrumento. ")
                    + (lacking == (int) others.size() ? (lacking == 1 ? txt ("Ese número no está en este SF2: sonaría con el primero que trae.")
                                                                      : txt ("Ninguno de esos números está en este SF2: sonarían todas con el primero que trae."))
                       : lacking == 1 ? txt ("Una pide un número que este SF2 no trae: sonaría con el primero.")
                                      : juce::String (lacking) + txt (" piden un número que este SF2 no trae: sonarían con el primero.")),
                txt ("Aplicar"), txt ("Cancelar"), trackWindow != nullptr ? static_cast<juce::Component*> (trackWindow.getComponent()) : this,
                juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), trackId] (int yes)
                                                     { if (yes == 1 && safe != nullptr) safe->spreadSoundFont (trackId, true); }));
            return;
        }
    }
    auto before = std::make_shared<std::vector<std::pair<uint32_t, SynthPatch>>>();
    for (auto id : others)
    {
        auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (id));
        if (synth == nullptr) continue;
        auto patch = synth->getPatch();
        before->push_back ({ id, patch });
        patch.recorded = true;
        soundfonts::putRef (patch, ref);
        synth->setPatch (patch);
        soundTouched (id);
    }
    project.dirty = true;
    project.notifyChanged();
    toast.show (file + txt (", también en ") + where + ".", txt ("Deshacer"), [this, before]
    {
        for (auto& [id, patch] : *before)
            if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (id)); synth != nullptr && project.song.indexOfTrack (id) >= 0)
            {
                synth->setPatch (patch);
                soundTouched (id);
            }
        project.dirty = true;
        project.notifyChanged();
    });
}

std::vector<DeviceShare::Sound> MainComponent::sharedSounds() const
{
    std::vector<DeviceShare::Sound> out;
    const auto add = [&out] (DeviceShare::Sound s)
    {
        for (auto& o : out) if (o.keys == s.keys) return;
        s.size = s.file.getSize();
        out.push_back (std::move (s));
    };
    for (auto& t : project.song.tracks)
    {
        if (! usesSoundFont (t)) continue;
        const auto ref = trackSoundFont (t.id);
        if (ref.empty())
        {
            // El de Configuración, si no es el de serie (y ya se sabe su huella)
            if (const auto id = soundfonts::idOfConfigured(); id.isNotEmpty())
                add ({ gmmap::soundFontFile().getFileName(), { id }, gmmap::soundFontFile(), 0 });
            continue;
        }
        const auto file = soundfonts::fileOf (ref);
        if (file == juce::File())
        {
            if (soundfonts::isPrint (ref.id)) add ({ ref.name, ref.part.isEmpty() ? juce::StringArray { ref.id } : juce::StringArray { ref.id, ref.part }, {}, 0 });
        }
        else if (soundfonts::isWhole (ref)) add ({ ref.name, { ref.id }, file, 0 });
        else                                add ({ ref.name, { ref.part }, file, 0 });
    }
    return out;
}

void MainComponent::pinConfiguredSoundFont (Song& song) const
{
    const auto id = soundfonts::idOfConfigured();
    if (id.isEmpty()) return;
    for (auto& t : song.tracks)
    {
        if (t.usesMidiOutput() || t.pluginXml.isNotEmpty() || t.synthPatch.isEmpty()) continue;
        auto patch = SynthPatch::fromJson (t.synthPatch);
        if (! patch.generalMidi || ! patch.recorded || patch.soundFont.isNotEmpty()) continue;
        soundfonts::putRef (patch, { id, gmmap::soundFontFile().getFileName(), {} });
        t.synthPatch = patch.toJson();
    }
}

void MainComponent::showSoundStep (DeviceShare::SoundStep step, const DeviceShare::Sound& s, double part)
{
    using Step = DeviceShare::SoundStep;
    const auto name = txt ("«") + s.name + txt ("»");
    const auto size = s.size > 0 ? " (" + soundFontsSize (s.size) + ")" : juce::String();
    const auto percent = juce::String (juce::roundToInt (part * 100.0)) + " %";
    const auto status = [this] (const juce::String& text, juce::uint32 ms)
    {
        statusNotice = text;
        statusNoticeUntil = juce::Time::getMillisecondCounter() + ms;
        updateStatus();
    };
    // Quien lo manda: en la barra de estado, sin molestar
    if (step == Step::Sending) { status (txt ("Mandando ") + name + size + txt (" para tus otros equipos: ") + percent, 60000); return; }
    if (step == Step::Sent)    { status (name + txt (": ya lo pueden traer tus otros equipos"), 6000); return; }
    if (step == Step::TooBig)
    {
        toast.show (name + size + txt (" es demasiado grande para mandarlo a tus otros equipos. En ellos, impórtalo, o ábreles una sesión que lo lleve dentro."), {}, {}, true);
        return;
    }
    // Quien lo trae: su aviso, con cómo va. Mientras tanto se puede seguir trabajando
    const auto meanwhile = txt (" Mientras tanto, suena con el de Configuración.");
    if (step == Step::Bringing || step == Step::Waiting)
    {
        const auto text = step == Step::Waiting ? name + txt (" no está aquí: tu otro equipo lo está mandando, y se pondrá solo.") + meanwhile
                                                : txt ("Trayendo ") + name + size + txt (" de tus otros equipos: ") + percent + "." + meanwhile;
        const auto kind = s.name + (step == Step::Waiting ? "?" : "");
        if (soundStepShown == kind) { soundNotice.change (text); return; }
        soundStepShown = kind;
        soundNotice.show (text, txt ("Ahora no"), [this, s] { if (deviceShare != nullptr) deviceShare->dontBring (s); soundNotice.hide(); }, true);
        return;
    }
    soundStepShown.clear();
    soundNotice.hide();
    if (step == Step::Brought) { toast.show (name + txt (" ya está en este equipo, y la obra suena con él."), {}, {}); return; }
    if (step == Step::Failed)  { status (txt ("No se ha podido pasar ") + name + txt (" entre tus equipos; se volverá a intentar"), 10000); return; }
    tellMissingSoundFonts (true); // no viene de ningún equipo: se puede importar
}

void MainComponent::tellMissingSoundFonts (bool evenShared)
{
    if (! evenShared && deviceShare != nullptr && deviceShare->sharing()) return; // (enseguida se ve si lo tiene otro equipo)
    std::vector<uint32_t> ids;
    juce::StringArray names, numbers;
    for (size_t i = 0; i < project.song.tracks.size(); ++i)
    {
        const auto& t = project.song.tracks[i];
        const auto ref = trackSoundFont (t.id);
        if (ref.empty() || ! usesSoundFont (t) || soundfonts::fileOf (ref) != juce::File() || renderCovers (t.id)) continue;
        ids.push_back (t.id);
        names.addIfNotAlreadyThere (txt ("«") + ref.name + txt ("»"));
        numbers.add (juce::String ((int) i + 1));
    }
    if (ids.empty()) return;
    const auto text = (names.size() == 1 ? txt ("En este equipo no está ") : txt ("En este equipo no están ")) + listed (names)
                    + (numbers.size() == 1 ? txt (": la pista ") + numbers[0]
                       : numbers.size() == (int) project.song.tracks.size() ? juce::String (txt (": todas las pistas"))
                       : numbers.size() > 6 ? ": " + juce::String (numbers.size()) + txt (" pistas") : txt (": las pistas ") + listed (numbers))
                    + (numbers.size() == 1 ? txt (" suena con el SF2 de Configuración.") : txt (" suenan con el SF2 de Configuración."));
    toast.show (text, txt ("Importarlo..."), [this, ids] { importTrackSoundFont (ids); }, true);
}

//============================================================================== dentro del archivo
std::vector<CarriedSoundFont> MainComponent::packSounds (Song& song) const
{
    std::vector<CarriedSoundFont> out;
    if (song.carrySounds <= 0) return out;
    struct Need { soundfonts::Ref ref; juce::File file; bool whole = true; std::vector<std::pair<Track*, SynthPatch>> tracks; };
    std::map<juce::String, Need> needs;
    for (auto& t : song.tracks)
    {
        if (t.usesMidiOutput() || t.pluginXml.isNotEmpty() || t.synthPatch.isEmpty()) continue;
        auto patch = SynthPatch::fromJson (t.synthPatch);
        if (! patch.generalMidi) continue;
        if (! patch.recorded)
        {
            // OPL: los sonidos que aquí están cambiados (los de fábrica los tienen todos)
            auto own = patch.own != nullptr ? *patch.own : gmmap::OwnMap();
            if (t.channel == 10)
                for (auto& [note, recipe] : gmmap::customDrumsNow()) own.drums.try_emplace (note, recipe);
            else
                for (int program : programsOf (t))
                    if (own.sounds.count (program) == 0 && gmmap::isCustom (program)) own.sounds[program] = gmmap::patchFor (program);
            if (own.empty()) continue;
            patch.own = std::make_shared<const gmmap::OwnMap> (std::move (own));
            t.synthPatch = patch.toJson();
            continue;
        }
        // SF2: el de la pista o, si es el de Configuración y no es el de serie, ese (desde ahora, en el archivo, el de la pista)
        auto ref = soundfonts::refOf (patch);
        auto file = ref.empty() ? gmmap::soundFontFile() : soundfonts::fileOf (ref);
        if (file == juce::File() || ! file.existsAsFile() || (ref.empty() && gmmap::isStockSoundFont (file))) continue;
        const bool whole = ref.empty() || soundfonts::isWhole (ref);
        if (ref.empty()) ref = { soundfonts::idOf (file), file.getFileName(), {} };
        if (ref.empty()) continue;
        auto& need = needs[file.getFullPathName()];
        need.ref = ref;
        need.file = file;
        need.whole = whole;
        need.tracks.push_back ({ &t, std::move (patch) });
    }
    for (auto& [path, need] : needs)
    {
        CarriedSoundFont c { need.ref.id, need.ref.name, need.whole ? juce::String() : need.ref.part, {} };
        if (! readWholeFile (need.file, c.data)) continue;
        if (song.carrySounds == 1)
        {
            std::set<std::pair<int, int>> wanted;
            if (const auto font = gmmap::readFont (c.data.getData(), c.data.getSize()))
                for (auto& [t, patch] : need.tracks)
                    for (int program : programsOf (*t)) wanted.insert (font->resolve (program, t->channel == 10));
            if (juce::MemoryBlock less; soundfonts::cut (c.data, wanted, less))
            {
                c.data = std::move (less);
                c.part = soundfonts::idOf (c.data);
            }
        }
        for (auto& [t, patch] : need.tracks)
        {
            soundfonts::putRef (patch, { c.id, c.name, c.part });
            t->synthPatch = patch.toJson();
        }
        out.push_back (std::move (c));
    }
    return out;
}

void MainComponent::setCarrySounds (int what)
{
    project.song.carrySounds = what;
    project.dirty = true;
    project.notifyChanged (false);
    statusNotice = what == 0 ? txt ("La obra se guarda sin los SF2 dentro: en otro equipo hará falta tenerlos")
                 : what == 1 ? txt ("Al guardar, dentro del archivo van los instrumentos que usa: sonará igual en cualquier equipo")
                             : txt ("Al guardar, dentro del archivo van los SF2 enteros: sonará igual en cualquier equipo, y allí se podrán elegir los demás instrumentos");
    statusNoticeUntil = juce::Time::getMillisecondCounter() + 8000;
    updateStatus();
}

std::pair<juce::StringArray, juce::int64> MainComponent::outsideSoundFonts() const
{
    juce::StringArray names, paths;
    juce::int64 bytes = 0;
    for (auto& t : project.song.tracks)
        if (usesSoundFont (t))
        {
            const auto ref = trackSoundFont (t.id);
            const auto file = ref.empty() ? gmmap::soundFontFile() : soundfonts::fileOf (ref);
            if (file == juce::File() || (ref.empty() && gmmap::isStockSoundFont (file)) || paths.contains (file.getFullPathName())) continue;
            paths.add (file.getFullPathName());
            names.addIfNotAlreadyThere (txt ("«") + (ref.empty() ? file.getFileName() : ref.name) + txt ("»"));
            bytes += file.getSize();
        }
    return { names, bytes };
}

juce::String MainComponent::soundFontsSize (juce::int64 bytes) { return juce::File::descriptionOfSizeInBytes (bytes).replaceCharacter ('.', ','); }

bool MainComponent::askCarryingSounds (std::function<void (bool go)> then)
{
    // Una vez por obra: suena con un SF2 que otros equipos no tienen por qué tener, y no se ha dicho qué hacer con él
    if (project.song.carrySounds >= 0) return false;
    const auto [names, bytes] = outsideSoundFonts();
    if (names.isEmpty()) return false;
    const bool one = names.size() == 1;
    auto* w = new juce::AlertWindow (one ? txt ("El SF2 de esta obra") : txt ("Los SF2 de esta obra"),
                                     txt ("La obra suena con ") + listed (names) + (one ? txt (", que en otro equipo puede no estar. ¿Va dentro del archivo?")
                                                                                      : txt (", que en otro equipo pueden no estar. ¿Van dentro del archivo?"))
                                         + txt ("\n\nSe cambia cuando quieras en Archivo › Sonidos dentro del archivo."),
                                     juce::MessageBoxIconType::QuestionIcon, this);
    w->addButton (txt ("Solo lo que usa"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ((one ? txt ("Entero (") : txt ("Enteros (")) + soundFontsSize (bytes) + ")", 2);
    w->addButton (txt ("No"), 3);
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<MainComponent> (this), then] (int answer)
    {
        if (safe == nullptr) return;
        if (answer > 0)
        {
            safe->project.song.carrySounds = answer == 3 ? 0 : answer;
            safe->project.dirty = true;
        }
        then (answer > 0);
    }), true);
    return true;
}
} // namespace ss
