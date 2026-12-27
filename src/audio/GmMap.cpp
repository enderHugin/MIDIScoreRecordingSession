// GmMap.cpp
#include "GmMap.h"
#include "../util/ReadFile.h"
#include "../model/GeneralMidi.h"
#include <atomic>
#include <cstdlib>
#include <juce_events/juce_events.h>
#include <map>
#include <mutex>

#define TSF_IMPLEMENTATION
#if defined (_MSC_VER)
 #pragma warning (push, 0)
#elif defined (__GNUC__)
 #pragma GCC diagnostic push
 #pragma GCC diagnostic ignored "-Wall"
 #pragma GCC diagnostic ignored "-Wextra"
 #pragma GCC diagnostic ignored "-Wconversion"
 #pragma GCC diagnostic ignored "-Wsign-conversion"
 #pragma GCC diagnostic ignored "-Wshadow"
 #pragma GCC diagnostic ignored "-Wdouble-promotion"
 #pragma GCC diagnostic ignored "-Wfloat-conversion"
 #pragma GCC diagnostic ignored "-Wcast-align"
 #pragma GCC diagnostic ignored "-Wold-style-cast"
 #pragma GCC diagnostic ignored "-Wuseless-cast"
 #pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
 #pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "../../third_party/tsf/tsf.h"
#if defined (_MSC_VER)
 #pragma warning (pop)
#elif defined (__GNUC__)
 #pragma GCC diagnostic pop
#endif

namespace ss::gmmap
{
DrumRecipe standardRecipe (int note);

namespace
{
std::mutex lock;
std::map<int, SynthPatch> customPatches;
std::map<int, DrumRecipe> customDrums;
std::map<int, SynthPatch> factoryPatches;  // el mapa de fábrica de su dueño, sobre el del programa
std::map<int, DrumRecipe> factoryDrums;
tsf* soundFont = nullptr;          // el original (las copias de cada sintetizador comparten sus muestras)
std::vector<SoundFontPreset> melodicPresets, drumPresets; // lo que trae
juce::File soundFontPath;
juce::File soundFontWanted;         // el pedido (mientras se prepara, el que se guarda como elegido)
std::atomic<int> mapVersion { 1 };


DrumRecipe defaultRecipe (int note)
{
    DrumRecipe r;
    auto tom = [&r] (float f) { r.f0 = f * 1.6f; r.f1 = f; r.sweep = 0.05f; r.toneDecay = 0.35f; r.tone = 0.9f; r.noise = 0.12f; r.noiseDecay = 0.05f; };
    switch (note)
    {
        case 35: case 36: r = { 150, 45, 0.06f, 0.38f, 1.0f, 0.01f, 0.2f, 0.2f, false }; break;     // bombo
        case 37: r = { 900, 700, 0.01f, 0.03f, 0.4f, 0.02f, 0.5f, 0.7f, false }; break;               // golpe en el aro
        case 38: case 40: r = { 230, 180, 0.02f, 0.10f, 0.45f, 0.18f, 0.85f, 0.55f, false }; break;  // caja
        case 39: r = { 0, 0, 0, 0, 0, 0.13f, 1.0f, 0.65f, false }; break;                             // palmada
        case 41: tom (75); break;  case 43: tom (95); break;  case 45: tom (115); break;
        case 47: tom (135); break; case 48: tom (160); break; case 50: tom (190); break;
        case 42: r = { 0, 0, 0, 0, 0, 0.045f, 0.55f, 0.93f, true }; break;                            // charles cerrado
        case 44: r = { 0, 0, 0, 0, 0, 0.08f, 0.45f, 0.93f, true }; break;                             // charles con el pie
        case 46: r = { 0, 0, 0, 0, 0, 0.45f, 0.5f, 0.92f, true }; break;                              // charles abierto
        case 49: case 57: r = { 0, 0, 0, 0, 0, 1.5f, 0.55f, 0.85f, true }; break;                     // platos
        case 51: case 59: r = { 3200, 3200, 0, 0.6f, 0.08f, 0.9f, 0.35f, 0.9f, true }; break;        // ride
        case 52: r = { 0, 0, 0, 0, 0, 1.1f, 0.6f, 0.8f, true }; break;                                // china
        case 53: r = { 950, 950, 0, 0.8f, 0.3f, 0.5f, 0.2f, 0.9f, true }; break;                      // campana del ride
        case 54: r = { 0, 0, 0, 0, 0, 0.25f, 0.5f, 0.95f, true }; break;                              // pandereta
        case 55: r = { 0, 0, 0, 0, 0, 0.6f, 0.5f, 0.88f, true }; break;                               // splash
        case 56: r = { 560, 560, 0, 0.25f, 0.6f, 0.02f, 0.1f, 0.8f, true }; break;                    // cencerro
        case 60: case 61: case 62: case 63: case 64:                                                 // bongós y congas
            r = { 420.0f - (note - 60) * 45.0f, 380.0f - (note - 60) * 45.0f, 0.02f, 0.18f, 0.8f, 0.02f, 0.15f, 0.5f, false }; break;
        case 65: case 66: tom (note == 65 ? 210.0f : 170.0f); break;                                 // timbales latinos
        case 69: case 70: r = { 0, 0, 0, 0, 0, 0.07f, 0.4f, 0.95f, false }; break;                    // cabasa, maracas
        case 75: r = { 2500, 2500, 0, 0.05f, 0.7f, 0, 0, 0.5f, false }; break;                         // claves
        case 76: case 77: r = { note == 76 ? 1100.0f : 850.0f, note == 76 ? 1000.0f : 780.0f, 0.01f, 0.07f, 0.7f, 0.01f, 0.1f, 0.6f, false }; break; // caja china
        case 80: case 81: r = { 4200, 4200, 0, note == 80 ? 0.15f : 1.1f, 0.35f, 0, 0, 0.5f, true }; break; // triángulo
        default: r = { 300, 250, 0.02f, 0.12f, 0.4f, 0.08f, 0.4f, 0.7f, false }; break;
    }
    return r;
}

/** Los juegos de batería GM: el mismo mapa de notas con otro carácter. */
DrumRecipe kitRecipe (int note, int kit, DrumRecipe r)
{
    const bool kick = note == 35 || note == 36, snare = note == 38 || note == 40 || note == 37 || note == 39;
    const bool tom = note == 41 || note == 43 || note == 45 || note == 47 || note == 48 || note == 50;
    const bool hat = note == 42 || note == 44 || note == 46;
    switch (kit)
    {
        case 8: // Room: más sala, cola más larga
            r.toneDecay *= 1.35f; r.noiseDecay *= 1.5f;
            break;
        case 16: // Power: más pegada y cuerpo
            if (kick) { r.f0 = 180; r.f1 = 50; r.toneDecay = 0.45f; r.noise = 0.35f; }
            if (snare) { r.tone = 0.7f; r.noise = 1.0f; r.noiseDecay = 0.24f; }
            if (tom) { r.toneDecay *= 1.4f; r.tone = 1.0f; }
            break;
        case 24: // Electronic: sintética, barridos largos
            if (kick) { r.f0 = 220; r.f1 = 50; r.sweep = 0.12f; r.toneDecay = 0.5f; r.noise = 0.0f; }
            if (snare) { r.f0 = 300; r.f1 = 160; r.sweep = 0.05f; r.tone = 0.8f; r.noise = 0.7f; r.highpass = 0.75f; }
            if (tom) { r.sweep = 0.25f; r.f0 *= 1.8f; r.noise = 0.0f; r.toneDecay *= 1.3f; }
            break;
        case 25: // TR-808: bombo largo y grave, caja con tono, charles finos
            if (kick) { r.f0 = 95; r.f1 = 42; r.sweep = 0.03f; r.toneDecay = 1.1f; r.noise = 0.0f; }
            if (snare && note != 39) { r.f0 = 240; r.f1 = 220; r.tone = 0.75f; r.toneDecay = 0.08f; r.noise = 0.6f; r.noiseDecay = 0.14f; r.highpass = 0.8f; }
            if (note == 39) { r.noiseDecay = 0.2f; r.highpass = 0.8f; }
            if (hat) { r.noiseDecay *= 0.6f; r.highpass = 0.97f; }
            if (tom) { r.sweep = 0.01f; r.noise = 0.0f; r.toneDecay *= 1.8f; }
            if (note == 56) { r.f0 = r.f1 = 800; r.toneDecay = 0.35f; } // cencerro del 808
            break;
        case 32: // Jazz: más suave y abierta
            if (kick) { r.f0 = 120; r.f1 = 60; r.toneDecay = 0.25f; r.noise = 0.05f; }
            if (snare) { r.tone = 0.3f; r.noiseDecay = 0.25f; r.highpass = 0.65f; }
            if (tom) { r.f0 *= 1.15f; r.f1 *= 1.15f; r.toneDecay *= 0.9f; }
            break;
        case 40: // Brush: escobillas en la caja (barrido de ruido, sin golpe de tono)
            if (snare) { r.tone = 0.08f; r.noise = 0.7f; r.noiseDecay = 0.35f; r.highpass = 0.7f; }
            if (kick) { r.toneDecay = 0.22f; r.noise = 0.0f; }
            if (hat) r.noise *= 0.8f;
            break;
        case 48: // Orchestra: bombo de concierto y timbales (tom = timbal afinado, largo)
            if (kick) { r.f0 = 70; r.f1 = 40; r.sweep = 0.1f; r.toneDecay = 1.4f; r.noise = 0.25f; r.noiseDecay = 0.4f; }
            if (tom) { r.sweep = 0.02f; r.f0 = r.f1 * 1.05f; r.toneDecay = 1.2f; r.noise = 0.05f; }
            if (snare) { r.noiseDecay = 0.3f; r.tone = 0.25f; }
            if (note == 49 || note == 57) r.noiseDecay = 2.5f; // platos de choque
            break;
        default: // 0 Standard; 56 SFX: el estándar
            break;
    }
    return r;
}


juce::var recipeToVar (const DrumRecipe& r)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("tonoDesde", r.f0); o->setProperty ("tonoHasta", r.f1); o->setProperty ("barrido", r.sweep);
    o->setProperty ("caidaTono", r.toneDecay); o->setProperty ("tono", r.tone);
    o->setProperty ("caidaRuido", r.noiseDecay); o->setProperty ("ruido", r.noise); o->setProperty ("brillo", r.highpass);
    o->setProperty ("metalico", r.metallic);
    return juce::var (o);
}

DrumRecipe recipeFromVar (const juce::var& v, DrumRecipe r)
{
    auto f = [&v] (const char* k, float def) { return (float) (double) v.getProperty (k, def); };
    r.f0 = f ("tonoDesde", r.f0); r.f1 = f ("tonoHasta", r.f1); r.sweep = f ("barrido", r.sweep);
    r.toneDecay = f ("caidaTono", r.toneDecay); r.tone = f ("tono", r.tone);
    r.noiseDecay = f ("caidaRuido", r.noiseDecay); r.noise = f ("ruido", r.noise); r.highpass = f ("brillo", r.highpass);
    r.metallic = (bool) v.getProperty ("metalico", r.metallic);
    return r;
}
} // namespace

DrumRecipe standardRecipe (int note)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        if (auto it = customDrums.find (note); it != customDrums.end())
            return it->second;
        if (auto it = factoryDrums.find (note); it != factoryDrums.end())
            return it->second;
    }
    return defaultRecipe (note);
}

DrumRecipe drumRecipe (int note, int kit, const OwnMap* own)
{
    if (own != nullptr)
        if (auto it = own->drums.find (note); it != own->drums.end())
            return kitRecipe (note, kit, it->second);
    return kitRecipe (note, kit, standardRecipe (note));
}

SynthPatch patchFor (int program)
{
    program = juce::jlimit (0, 127, program);
    {
        const std::lock_guard<std::mutex> g (lock);
        if (auto it = customPatches.find (program); it != customPatches.end())
            return it->second;
        if (auto it = factoryPatches.find (program); it != factoryPatches.end())
            return it->second;
    }
    auto p = SynthPatch::forGmProgram (program);
    p.name = "GM " + juce::String (program + 1) + ": " + gmInstrumentName (program);
    return p;
}

std::map<int, SynthPatch> customPatchesNow()
{
    const std::lock_guard<std::mutex> g (lock);
    return customPatches;
}

std::map<int, DrumRecipe> customDrumsNow()
{
    const std::lock_guard<std::mutex> g (lock);
    return customDrums;
}

void setFactory (std::map<int, SynthPatch> patches, std::map<int, DrumRecipe> drums)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        for (auto& [program, p] : patches) p.generalMidi = false;
        factoryPatches = std::move (patches);
        factoryDrums = std::move (drums);
    }
    changed();
}

juce::var drumToVar (const DrumRecipe& r) { return recipeToVar (r); }
DrumRecipe drumFromVar (const juce::var& v, int note) { return recipeFromVar (v, defaultRecipe (note)); }

bool isCustom (int program)
{
    const std::lock_guard<std::mutex> g (lock);
    return customPatches.count (program) > 0;
}

void setPatch (int program, const SynthPatch& patch)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        auto p = patch;
        p.generalMidi = false;
        customPatches[juce::jlimit (0, 127, program)] = p;
    }
    changed();
}

void resetPatch (int program)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        customPatches.erase (program);
    }
    changed();
}

namespace
{
std::atomic<int> soundFontRequest { 0 }; // la última petición: si llega otra mientras se prepara una, manda la nueva
std::atomic<bool> soundFontBusy { false };

void soundFontNews()
{
    ++mapVersion;
    if (onSoundFontChanged())
        onSoundFontChanged()();
}

tsf* parseSoundFont (const void* data, size_t size, const juce::File& file, juce::String& error)
{
    auto* f = size < 12 ? nullptr : tsf_load_memory (data, (int) size);
    if (f == nullptr)
        error = file.getFileName() + juce::String::fromUTF8 (" no es un SoundFont (.sf2) v\xc3\xa1lido.");
    return f;
}

tsf* openSoundFont (const juce::File& file, juce::String& error)
{
    juce::MemoryBlock data;
    if (! readWholeFile (file, data))
    {
        error = "No se pudo leer " + file.getFullPathName();
        return nullptr;
    }
    return parseSoundFont (data.getData(), data.getSize(), file, error);
}

std::vector<SoundFontPreset> presetsOf (const tsf* f, int bank)
{
    std::vector<SoundFontPreset> out;
    for (int i = 0; f != nullptr && i < f->presetNum; ++i) // (ya van por banco y número)
    {
        const auto& p = f->presets[i];
        if (p.bank != bank || p.preset > 127) continue;
        int length = 0;
        while (length < 20 && p.presetName[length] != 0) ++length;
        // Casi siempre ASCII; si no, UTF-8, y si tampoco, Latin-1
        juce::String name;
        if (juce::CharPointer_UTF8::isValidString (p.presetName, length)) name = juce::String::fromUTF8 (p.presetName, length);
        else for (int k = 0; k < length; ++k) name += juce::String::charToString ((juce::juce_wchar) (juce::uint8) p.presetName[k]);
        out.push_back ({ p.preset, name.trim() });
    }
    return out;
}

void useSoundFont (tsf* f, const juce::File& file)
{
    auto melodic = presetsOf (f, 0), drums = presetsOf (f, 128);
    {
        const std::lock_guard<std::mutex> g (lock);
        if (soundFont != nullptr)
            tsf_close (soundFont); // las copias que queden siguen funcionando hasta que se cierren
        soundFont = f;
        melodicPresets = std::move (melodic);
        drumPresets = std::move (drums);
        soundFontPath = soundFontWanted = file;
    }
    soundFontBusy = false;
    soundFontNews();
}

void loadWith (std::function<tsf* (juce::String&)> open, const juce::File& file, SoundFontDone done)
{
    const int request = ++soundFontRequest;
    {
        const std::lock_guard<std::mutex> g (lock);
        soundFontWanted = file;
    }
    soundFontBusy = true;
    soundFontNews();
    juce::Thread::launch ([open = std::move (open), file, request, done = std::move (done)]
    {
        juce::String error;
        auto* f = open (error);
        juce::MessageManager::callAsync ([f, file, request, done, error]
        {
            if (request != soundFontRequest.load())
            {
                if (f != nullptr) tsf_close (f);
                return;
            }
            if (f != nullptr)
                useSoundFont (f, file);
            else
            {
                {
                    const std::lock_guard<std::mutex> g (lock);
                    soundFontWanted = soundFontPath; // se queda el de antes
                }
                soundFontBusy = false;
                soundFontNews();
            }
            if (done) done (f != nullptr, error);
        });
    });
}
}

bool loadSoundFont (const juce::File& file, juce::String& error)
{
    ++soundFontRequest;
    auto* f = openSoundFont (file, error);
    if (f == nullptr)
        return false;
    useSoundFont (f, file);
    return true;
}

void loadSoundFontInBackground (const juce::File& file, SoundFontDone done)
{
    loadWith ([file] (juce::String& error) { return openSoundFont (file, error); }, file, std::move (done));
}

void loadSoundFontInBackground (void* data, int size, const juce::File& name, SoundFontDone done)
{
    loadWith ([data, size, name] (juce::String& error)
    {
        auto* f = parseSoundFont (data, (size_t) size, name, error);
        std::free (data);
        return f;
    }, name, std::move (done));
}

bool soundFontLoading() { return soundFontBusy.load(); }

void clearSoundFont()
{
    ++soundFontRequest;
    {
        const std::lock_guard<std::mutex> g (lock);
        if (soundFont != nullptr)
            tsf_close (soundFont);
        soundFont = nullptr;
        melodicPresets.clear();
        drumPresets.clear();
        soundFontPath = soundFontWanted = juce::File();
    }
    soundFontBusy = false;
    soundFontNews();
}

namespace { juce::File stockSoundFont; }

void setStockSoundFont (const juce::File& f)
{
    const std::lock_guard<std::mutex> g (lock);
    stockSoundFont = f;
}

juce::File stockSoundFontFile()
{
    {
        const std::lock_guard<std::mutex> g (lock);
        if (stockSoundFont != juce::File()) return stockSoundFont;
    }
    return bundledSoundFontFile();
}

bool isStockSoundFont (const juce::File& f)
{
    return f == stockSoundFontFile() || f == bundledSoundFontFile() || f.getParentDirectory().getFileName() == "sonidos-de-serie";
}

juce::File soundFontWantedFile()
{
    const std::lock_guard<std::mutex> g (lock);
    return soundFontWanted;
}

juce::File bundledSoundFontFile()
{
   #if JUCE_WASM
    // En el navegador no está en su disco: se baja (una vez) a la caché y de ahí a la memoria
    return juce::File ("/sonidos/GeneralUser-GS.sf2");
   #else
    const auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
    for (auto dir : { exeDir, exeDir.getParentDirectory(), exeDir.getParentDirectory().getParentDirectory() })
    {
        const auto f = dir.getChildFile ("sonidos/GeneralUser-GS.sf2");
        if (f.existsAsFile())
            return f;
    }
    // El que se bajó el propio programa, si donde está instalado no se puede escribir
    if (const auto own = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                             .getChildFile ("MIDIScoreRecordingSession/sonidos/GeneralUser-GS.sf2");
        own.existsAsFile() || ! exeDir.hasWriteAccess())
        return own;
    return exeDir.getChildFile ("sonidos/GeneralUser-GS.sf2");
   #endif
}

juce::File soundFontFile()
{
    const std::lock_guard<std::mutex> g (lock);
    return soundFontPath;
}

std::vector<SoundFontPreset> soundFontPresets (bool drums)
{
    const std::lock_guard<std::mutex> g (lock);
    return drums ? drumPresets : melodicPresets;
}

juce::String soundFontPresetName (int program, bool drums)
{
    const std::lock_guard<std::mutex> g (lock);
    for (auto& p : drums ? drumPresets : melodicPresets)
        if (p.program == program) return p.name.isNotEmpty() ? p.name : juce::String (program + 1);
    return {};
}

namespace
{
tsf* copyOf (tsf* original)
{
    auto* copy = original != nullptr ? tsf_copy (original) : nullptr;
    if (copy != nullptr)
        tsf_set_max_voices (copy, 96); // sin reservar memoria al tocar
    return copy;
}
}

Font::~Font()
{
    if (original != nullptr)
        tsf_close (original);
}

tsf* Font::newInstance() const
{
    const std::lock_guard<std::mutex> g (lock); // (las copias llevan la cuenta de las muestras compartidas)
    return copyOf (original);
}

std::pair<int, int> Font::resolve (int program, bool ofDrums) const
{
    if (original == nullptr || original->presetNum <= 0) return { -1, -1 };
    auto* f = newInstance();
    if (f == nullptr) return { -1, -1 };
    const int channel = ofDrums ? 9 : 0;
    if (tsf_channel_set_presetnumber (f, channel, program, ofDrums ? 1 : 0) == 0)
        tsf_channel_set_presetindex (f, channel, 0);
    const int index = juce::jlimit (0, original->presetNum - 1, tsf_channel_get_preset_index (f, channel));
    const std::pair<int, int> out { original->presets[index].bank, original->presets[index].preset };
    closeSoundFontInstance (f);
    return out;
}

std::shared_ptr<const Font> readFont (const void* data, size_t size)
{
    auto* f = size < 12 || size > 0x7fffffff ? nullptr : tsf_load_memory (data, (int) size);
    if (f == nullptr) return nullptr;
    auto font = std::make_shared<Font>();
    font->original = f;
    font->melodic = presetsOf (f, 0);
    font->drums = presetsOf (f, 128);
    return font;
}

tsf* newSoundFontInstance()
{
    const std::lock_guard<std::mutex> g (lock);
    return copyOf (soundFont);
}

void closeSoundFontInstance (tsf* f)
{
    const std::lock_guard<std::mutex> g (lock);
    if (f != nullptr)
        tsf_close (f);
}

int version() { return mapVersion.load(); }

juce::var toVar (bool withLocalPaths)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("tipo", "mapa-gm-midi-score-recording-session");
    root->setProperty ("version", 1);
    juce::Array<juce::var> instruments;
    for (int p = 0; p < 128; ++p)
    {
        auto v = patchFor (p).toVar();
        if (auto* o = v.getDynamicObject())
        {
            o->setProperty ("programa", p + 1);
            o->setProperty ("personalizado", isCustom (p));
        }
        instruments.add (v);
    }
    root->setProperty ("instrumentos", instruments);
    auto* drums = new juce::DynamicObject();
    for (int note = 35; note <= 81; ++note)
        drums->setProperty (juce::String (note), recipeToVar (standardRecipe (note)));
    root->setProperty ("bateria", juce::var (drums));
    juce::Array<juce::var> ownDrums; // cuáles de ellos son cambios de aquí (los demás, de fábrica)
    for (auto& entry : customDrumsNow()) ownDrums.add (entry.first);
    root->setProperty ("bateriaPropia", ownDrums);
    juce::File sf;
    {
        const std::lock_guard<std::mutex> g (lock);
        sf = soundFontWanted;
    }
    if (sf != juce::File() && ! isStockSoundFont (sf))
        root->setProperty ("soundfont", withLocalPaths ? sf.getFullPathName() : sf.getFileName());
    if (withLocalPaths) // lo de este equipo: el set de las obras de antes y el de las pistas nuevas
    {
        root->setProperty ("realista", SynthPatch::oldWorksRecorded.load());
        root->setProperty ("setNuevas", SynthPatch::newTracksRecorded.load() ? "sf2" : "opl");
    }
    return juce::var (root);
}

bool fromVar (const juce::var& v, juce::String& error, bool ownSettings)
{
    if (v.getProperty ("tipo", {}).toString() != "mapa-gm-midi-score-recording-session")
    {
        error = juce::String::fromUTF8 ("Ese archivo no es un mapa General MIDI.");
        return false;
    }
    std::map<int, SynthPatch> patches;
    if (auto* list = v["instrumentos"].getArray())
        for (auto& item : *list)
        {
            const int p = (int) item.getProperty ("programa", 0) - 1;
            // Solo los cambiados (los de fábrica se dejan como de fábrica: si mejoran, se notará)
            if (p >= 0 && p < 128 && (bool) item.getProperty ("personalizado", true))
                patches[p] = SynthPatch::fromVar (item);
        }
    std::map<int, DrumRecipe> drums;
    if (auto* o = v["bateria"].getDynamicObject())
        for (auto& [name, value] : o->getProperties())
        {
            const int note = name.toString().getIntValue();
            if (note >= 35 && note <= 81)
            {
                if (const auto* own = v["bateriaPropia"].getArray())
                {
                    if (own->contains (juce::var (note)))
                        drums[note] = recipeFromVar (value, defaultRecipe (note));
                    continue;
                }
                // (los mapas de antes no lo dicen: los que no son como los del programa)
                const auto r = recipeFromVar (value, defaultRecipe (note));
                const auto d = defaultRecipe (note);
                const bool same = juce::approximatelyEqual (r.f0, d.f0) && juce::approximatelyEqual (r.f1, d.f1)
                                  && juce::approximatelyEqual (r.sweep, d.sweep) && juce::approximatelyEqual (r.toneDecay, d.toneDecay)
                                  && juce::approximatelyEqual (r.tone, d.tone) && juce::approximatelyEqual (r.noiseDecay, d.noiseDecay)
                                  && juce::approximatelyEqual (r.noise, d.noise) && juce::approximatelyEqual (r.highpass, d.highpass)
                                  && r.metallic == d.metallic;
                if (! same)
                    drums[note] = r;
            }
        }
    {
        const std::lock_guard<std::mutex> g (lock);
        customPatches = std::move (patches);
        customDrums = std::move (drums);
    }
    if (ownSettings)
    {
        // (hasta la 0.89 era un solo ajuste para todo: con otro SoundFont elegido, sonaban con ese)
        SynthPatch::oldWorksRecorded = (bool) v.getProperty ("realista", true)
                                       || (! v.hasProperty ("setNuevas") && v.getProperty ("soundfont", {}).toString().isNotEmpty());
        SynthPatch::newTracksRecorded = v.getProperty ("setNuevas", {}).toString() == "sf2";
    }
    // SoundFont: si es una ruta que existe, se carga; si solo es un nombre, se busca junto al mapa (lo hace quien importa)
    const auto sf = v.getProperty ("soundfont", {}).toString();
    // (el de serie, no: lo prepara el programa al arrancar)
    if (sf.isNotEmpty() && juce::File::isAbsolutePath (sf) && ! sf.replaceCharacter ('\\', '/').endsWith ("/sonidos/GeneralUser-GS.sf2") && juce::File (sf).existsAsFile())
        loadSoundFontInBackground (juce::File (sf));
    changed();
    return true;
}

bool exportTo (const juce::File& file)
{
    return file.replaceWithText (juce::JSON::toString (toVar (false)));
}

bool importFrom (const juce::File& file, juce::String& error)
{
    const auto v = juce::JSON::parse (file.loadFileAsString());
    if (! fromVar (v, error))
        return false;
    // El SoundFont del mapa, si está junto al archivo
    const auto sf = v.getProperty ("soundfont", {}).toString();
    if (sf.isNotEmpty() && ! juce::File::isAbsolutePath (sf))
    {
        const auto beside = file.getSiblingFile (sf);
        if (beside.existsAsFile())
            loadSoundFontInBackground (beside);
        else
            error = juce::String::fromUTF8 ("El mapa usa el SoundFont \xc2\xab") + sf + juce::String::fromUTF8 ("\xc2\xbb, que no est\xc3\xa1 junto al archivo: las pistas SF2 siguen con el de antes.");
    }
    return true;
}

void resetAll()
{
    {
        const std::lock_guard<std::mutex> g (lock);
        customPatches.clear();
        customDrums.clear();
    }
    changed();
}

std::function<void()>& onChanged()
{
    static std::function<void()> fn;
    return fn;
}

std::function<void()>& onSoundFontChanged()
{
    static std::function<void()> fn;
    return fn;
}

void changed()
{
    ++mapVersion;
    if (onChanged())
        onChanged()();
}
} // namespace ss::gmmap
