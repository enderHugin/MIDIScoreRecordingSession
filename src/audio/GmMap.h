// GmMap.h
#pragma once
#include "SynthPatch.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <functional>
#include <map>
#include <memory>

struct tsf;

namespace ss::gmmap
{
/** Un golpe de batería General MIDI hecho con un tono que baja (bombo, timbales) y ruido filtrado
    (caja, platos). Las notas 35-81 del canal 10. */
struct DrumRecipe
{
    float f0 = 0, f1 = 0, sweep = 0.05f, toneDecay = 0.2f, tone = 0;   // tono: de f0 a f1 Hz
    float noiseDecay = 0.1f, noise = 0, highpass = 0.5f;                  // ruido
    bool metallic = false;                                                // platos, cencerro, triángulo
};

/** El sonido de un instrumento General MIDI: el del mapa (si se cambió) o el de fábrica. */
SynthPatch patchFor (int program);
bool isCustom (int program);
void setPatch (int program, const SynthPatch& patch);   // en el mapa (sustituye al de fábrica)
void resetPatch (int program);
/** Lo que hay cambiado en el mapa de este equipo. */
std::map<int, SynthPatch> customPatchesNow();
std::map<int, DrumRecipe> customDrumsNow();
/** El mapa de fábrica de su dueño (FactorySounds): lo cambiado sobre el del programa. El de este equipo manda sobre él. */
void setFactory (std::map<int, SynthPatch>, std::map<int, DrumRecipe>);
juce::var drumToVar (const DrumRecipe&);
DrumRecipe drumFromVar (const juce::var&, int note);
/** Un golpe de batería (nota 35-81 del canal 10) en un juego (0 Standard, 8 Room, 16 Power...). */
DrumRecipe drumRecipe (int note, int kit, const struct OwnMap* own = nullptr); // own: los que trae la obra, que mandan

/** SoundFont (.sf2) del set SF2: con él suenan las pistas General MIDI que lo llevan (SynthPatch::recorded). */
bool loadSoundFont (const juce::File& file, juce::String& error); // (parando hasta tenerlo: solo para las pruebas)
/** Lo mismo, en otro hilo: abrir 32 MB de muestras no hace esperar. done, en el hilo de mensajes (si entre medias se
    pide otro, manda el último y del primero no se avisa). */
using SoundFontDone = std::function<void (bool ok, juce::String error)>;
void loadSoundFontInBackground (const juce::File& file, SoundFontDone done = {});
/** Ya bajado a memoria (la web): 'data', de malloc, se libera aquí. 'name': el archivo que dice ser. */
void loadSoundFontInBackground (void* data, int size, const juce::File& name, SoundFontDone done = {});
bool soundFontLoading();
void clearSoundFont();
juce::File soundFontFile();
/** El de serie: GeneralUser GS (en el escritorio, con el programa; en la web, solo su nombre: se baja a memoria). */
juce::File bundledSoundFontFile();
/** El de serie que haya elegido el dueño de lo de fábrica (FactoryStart); sin elegir, el que trae el programa. */
void setStockSoundFont (const juce::File&);
juce::File stockSoundFontFile();
bool isStockSoundFont (const juce::File&);   // el de serie, de ahora o de antes: no lo ha elegido quien usa el programa
juce::File soundFontWantedFile();            // el que se está preparando (o el que hay)

/** Lo que trae el SoundFont que hay: sus instrumentos (banco 0) o sus baterías (banco 128), con su número (0-127) y el
    nombre que llevan dentro (el formato solo guarda 20 letras). Vacío si no hay ninguno listo. */
struct SoundFontPreset { int program = 0; juce::String name; };
std::vector<SoundFontPreset> soundFontPresets (bool drums);
/** El nombre de uno; vacío si el SoundFont no lo trae (o no hay ninguno listo). */
juce::String soundFontPresetName (int program, bool drums);

/** Un SoundFont ya leído, aparte del de Configuración (el de una pista): sus muestras y lo que trae. */
struct Font
{
    Font() = default;
    ~Font();
    std::vector<SoundFontPreset> melodic, drums;
    const std::vector<SoundFontPreset>& presets (bool ofDrums) const { return ofDrums ? drums : melodic; }
    /** Una copia para un sintetizador (comparte las muestras); se cierra con closeSoundFontInstance. */
    tsf* newInstance() const;
    /** Con qué suena de verdad un número (banco y número): si no lo trae, el que suena en su lugar. {-1, -1}: nada. */
    std::pair<int, int> resolve (int program, bool ofDrums) const;
    tsf* original = nullptr;
    JUCE_DECLARE_NON_COPYABLE (Font)
};
/** nullptr si no es un SoundFont que se pueda abrir. */
std::shared_ptr<const Font> readFont (const void* data, size_t size);

/** Sonidos OPL que trae la propia obra, para que suenen igual donde el mapa no está cambiado (SynthPatch::own). */
struct OwnMap
{
    std::map<int, SynthPatch> sounds;   // por programa
    std::map<int, DrumRecipe> drums;    // por nota
    bool empty() const { return sounds.empty() && drums.empty(); }
};

/** Una copia propia del SoundFont para un sintetizador (comparte las muestras); nullptr si no hay. */
tsf* newSoundFontInstance();
void closeSoundFontInstance (tsf*);
/** Cambia cada vez que cambia el mapa o el SoundFont. */
int version();

/** El mapa completo, para exportarlo e importarlo (instrumentos, batería y nombre del SoundFont). */
juce::var toVar (bool withLocalPaths);
bool fromVar (const juce::var& v, juce::String& error, bool ownSettings = false); // ownSettings: lo guardado aquí, no un mapa importado
bool exportTo (const juce::File& file);
bool importFrom (const juce::File& file, juce::String& error);
void resetAll();

/** Lo avisa la ventana principal (vuelve a preparar los sintetizadores y guarda el mapa). */
std::function<void()>& onChanged();
/** El SoundFont: ya listo, cambiado, o empieza a cargarse. */
std::function<void()>& onSoundFontChanged();
void changed();
} // namespace ss::gmmap
