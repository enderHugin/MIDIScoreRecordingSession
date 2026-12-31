// TracksUI.cpp
// Separar la percusión en una pista por instrumento, y unir pistas.
#include "MainComponent.h"
#include "../audio/BasicSynth.h"
#include "../audio/Sampler.h"
#include "../audio/Dx7Synth.h"
#include "../audio/AdditiveSynth.h"
#include "../model/Percussion.h"

namespace ss
{
bool MainComponent::canSplitPercussion (int track) const
{
    const auto& all = project.song.tracks;
    return track >= 0 && track < (int) all.size() && all[(size_t) track].percussion != 0
           && percussion::piecesIn (all[(size_t) track]).size() > 1;
}

void MainComponent::splitPercussion (int track, bool sure)
{
    if (! canSplitPercussion (track)) return;
    const auto id = project.song.tracks[(size_t) track].id;
    const int pieces = (int) percussion::piecesIn (project.song.tracks[(size_t) track]).size();

    // Un plugin se abre otra vez en cada pista: si los hay, se dice cuántos van a ser
    juce::StringArray copies;
    if (auto* p = engine.getProcessor (id); p != nullptr && dynamic_cast<BasicSynth*> (p) == nullptr && dynamic_cast<Sampler*> (p) == nullptr && dynamic_cast<Dx7Synth*> (p) == nullptr && dynamic_cast<AdditiveSynth*> (p) == nullptr)
        copies.add (engine.instrumentName (id));
    for (int i = 0; i < Track::numInserts; ++i)
        if (engine.getInsert (id, i) != nullptr) copies.add (engine.insertName (id, i));
    if (! sure && ! copies.isEmpty())
    {
        juce::Component::SafePointer<MainComponent> safe (this);
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon).withTitle (txt ("Separar la percusión"))
                                          .withMessage (txt ("Salen ") + juce::String (pieces) + txt (" pistas, y cada una abre los suyos: ") + juce::String (pieces) + txt (" veces ")
                                                        + copies.joinIntoString (", ") + txt (".\nCuesta más memoria y más procesador que en una sola pista."))
                                          .withButton ("Separar").withButton ("Cancelar").withAssociatedComponent (this),
                                      [safe, id] (int answer)
        {
            if (safe == nullptr || answer != 1) return;
            safe->splitPercussion (safe->project.song.indexOfTrack (id), true);
        });
        return;
    }

    const auto ids = project.splitPercussion (track);
    if (ids.size() < 2) return;
    project.dispatchPendingMessages(); // (que las pistas nuevas estén ya en el motor)
    copyInstrument (ids.front(), { ids.begin() + 1, ids.end() });
    juce::StringArray names;
    for (auto i : ids)
        if (auto* t = project.song.findTrack (i)) names.add (t->name);
    toast.show (txt ("Separada en ") + juce::String ((int) ids.size()) + txt (" pistas: ") + names.joinIntoString (", ") + txt (". Para juntar dos o más: Pista › Unir a esta pista"), {}, nullptr);
}

void MainComponent::copyInstrument (uint32_t from, const std::vector<uint32_t>& to)
{
    auto* source = project.song.findTrack (from);
    if (source == nullptr) return;
    Song one;
    one.tracks.push_back (*source);
    engine.storeInstrumentStates (one);
    keepSkippedPlugins (one);
    const auto& t = one.tracks.front();
    const auto describe = [] (const juce::String& xml, juce::PluginDescription& d)
    {
        const auto x = juce::parseXML (xml);
        return x != nullptr && d.loadFromXml (*x);
    };
    for (auto id : to)
    {
        if (auto it = skippedInstruments.find (from); it != skippedInstruments.end()) skippedInstruments[id] = it->second;
        if (auto it = skippedInserts.find (from); it != skippedInserts.end()) skippedInserts[id] = it->second;

        juce::PluginDescription d;
        if (t.pluginXml.isEmpty())
        {
            if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (id)))
            {
                if (t.synthPatch.isNotEmpty()) synth->setPatch (SynthPatch::fromJson (t.synthPatch));
                synth->setGmProgram (juce::jmax (0, t.program));
            }
        }
        else if (auto* sampler = dynamic_cast<Sampler*> (engine.getProcessor (from)))
        {
            engine.loadPlugin (id, Sampler::description(), {}, nullptr);
            if (auto* mine = dynamic_cast<Sampler*> (engine.getProcessor (id))) mine->shareInstrument (sampler->getInstrument());
        }
        else if (describe (t.pluginXml, d) && ! skipPluginNames.contains (d.name))
            engine.loadPlugin (id, d, t.pluginState, [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::String&) { if (safe != nullptr) safe->project.notifyChanged (false); });

        for (auto& fx : t.inserts)
            if (juce::PluginDescription e; describe (fx.pluginXml, e) && ! skipPluginNames.contains (e.name))
                engine.loadInsert (id, fx.slot, e, fx.state, fx.bypass, [safe = juce::Component::SafePointer<MainComponent> (this)] (const juce::String&) { if (safe != nullptr) safe->project.notifyChanged (false); });
    }
    project.notifyChanged (false);
}

//============================================================================== unir
std::vector<int> MainComponent::joinable (int track) const
{
    std::vector<int> out;
    const auto& all = project.song.tracks;
    if (track < 0 || track >= (int) all.size()) return out;
    const bool drums = all[(size_t) track].percussion != 0;
    for (int i = 0; i < (int) all.size(); ++i)
        if (i != track && (all[(size_t) i].percussion != 0) == drums) out.push_back (i);
    return out;
}

juce::PopupMenu MainComponent::joinMenu (int track) const
{
    juce::PopupMenu m;
    const auto others = joinable (track);
    const auto& all = project.song.tracks;
    for (int i : others)
        m.addItem (joinMenuBase + 1 + i, juce::String (i + 1) + " - " + all[(size_t) i].name);
    if (others.size() > 1 && all[(size_t) track].percussion != 0)
    {
        m.addSeparator();
        m.addItem (joinMenuBase, txt ("Toda la percusión, en esta pista"));
    }
    return m;
}

void MainComponent::joinInto (int track, int menuId)
{
    const auto others = joinable (track);
    std::vector<int> sources;
    if (menuId == joinMenuBase) sources = others;
    else if (std::find (others.begin(), others.end(), menuId - joinMenuBase - 1) != others.end()) sources = { menuId - joinMenuBase - 1 };
    if (sources.empty()) return;

    // La unión suena con lo de esta pista: si alguna sonaba con otra cosa, se dice
    Song before;
    before.tracks.push_back (project.song.tracks[(size_t) track]);
    for (int s : sources) before.tracks.push_back (project.song.tracks[(size_t) s]);
    engine.storeInternalSynthPatches (before);
    engine.storeInstrumentIdentities (before);
    const auto& into = before.tracks.front();
    juce::StringArray names;
    bool other = false;
    for (size_t i = 1; i < before.tracks.size(); ++i)
    {
        const auto& t = before.tracks[i];
        names.add (txt ("«") + t.name + txt ("»"));
        other = other || t.pluginXml != into.pluginXml || t.synthPatch != into.synthPatch || t.program != into.program || t.inserts.size() != into.inserts.size()
             || t.volume != into.volume || t.pan != into.pan;
    }
    const auto id = into.id;
    project.joinTracks (sources, track);
    const auto name = project.song.findTrack (id) != nullptr ? project.song.findTrack (id)->name : into.name;
    toast.show ((names.size() == 1 ? names[0] + txt (" está ahora en «") : names.size() > 4 ? juce::String (names.size()) + txt (" pistas están ahora en «") : names.joinIntoString (", ") + txt (" están ahora en «"))
                    + name + txt ("»") + (other ? txt (": suena con su instrumento, su volumen y su panorama") : juce::String()),
                {}, nullptr);
}
} // namespace ss
