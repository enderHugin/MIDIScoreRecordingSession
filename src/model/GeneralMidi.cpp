// GeneralMidi.cpp
#include "GeneralMidi.h"

namespace ss
{
const char* gmInstrumentName (int program)
{
    static const char* names[128] = {
        "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano", "Honky-tonk Piano", "Electric Piano 1",
        "Electric Piano 2", "Harpsichord", "Clavinet", "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba",
        "Xylophone", "Tubular Bells", "Dulcimer", "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
        "Reed Organ", "Accordion", "Harmonica", "Tango Accordion", "Acoustic Guitar (nylon)", "Acoustic Guitar (steel)",
        "Electric Guitar (jazz)", "Electric Guitar (clean)", "Electric Guitar (muted)", "Overdriven Guitar",
        "Distortion Guitar", "Guitar Harmonics", "Acoustic Bass", "Electric Bass (finger)", "Electric Bass (pick)",
        "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2", "Violin", "Viola", "Cello",
        "Contrabass", "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani", "String Ensemble 1",
        "String Ensemble 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs", "Voice Oohs", "Synth Voice",
        "Orchestra Hit", "Trumpet", "Trombone", "Tuba", "Muted Trumpet", "French Horn", "Brass Section", "Synth Brass 1",
        "Synth Brass 2", "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax", "Oboe", "English Horn", "Bassoon",
        "Clarinet", "Piccolo", "Flute", "Recorder", "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
        "Lead 1 (square)", "Lead 2 (sawtooth)", "Lead 3 (calliope)", "Lead 4 (chiff)", "Lead 5 (charang)",
        "Lead 6 (voice)", "Lead 7 (fifths)", "Lead 8 (bass + lead)", "Pad 1 (new age)", "Pad 2 (warm)",
        "Pad 3 (polysynth)", "Pad 4 (choir)", "Pad 5 (bowed)", "Pad 6 (metallic)", "Pad 7 (halo)", "Pad 8 (sweep)",
        "FX 1 (rain)", "FX 2 (soundtrack)", "FX 3 (crystal)", "FX 4 (atmosphere)", "FX 5 (brightness)",
        "FX 6 (goblins)", "FX 7 (echoes)", "FX 8 (sci-fi)", "Sitar", "Banjo", "Shamisen", "Koto", "Kalimba", "Bagpipe",
        "Fiddle", "Shanai", "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock", "Taiko Drum", "Melodic Tom",
        "Synth Drum", "Reverse Cymbal", "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet",
        "Telephone Ring", "Helicopter", "Applause", "Gunshot" };
    return names[juce::jlimit (0, 127, program)];
}

const std::vector<DrumKit>& gmDrumKits()
{
    static const std::vector<DrumKit> kits {
        { 0, "Standard" }, { 8, "Room" }, { 16, "Power" }, { 24, "Electronic" }, { 25, "TR-808" },
        { 32, "Jazz" }, { 40, "Brush" }, { 48, "Orchestra" }, { 56, "SFX" } };
    return kits;
}

const char* gmDrumKitName (int program)
{
    for (auto& k : gmDrumKits())
        if (k.program == program)
            return k.name;
    return nullptr;
}

int validDrumKit (int program)
{
    return gmDrumKitName (program) != nullptr ? program : 0;
}

int guessProgramFromName (const juce::String& trackName, bool& isDrums)
{
    // Sin tildes y en minúsculas, para comparar "Violín", "violin", "VIOLIN"...
    auto plain = [] (juce::String s)
    {
        s = s.toLowerCase();
        const char* from[] = { "\xc3\xa1", "\xc3\xa9", "\xc3\xad", "\xc3\xb3", "\xc3\xba", "\xc3\xb1", "\xc3\xbc" };
        const char* to[] = { "a", "e", "i", "o", "u", "n", "u" };
        for (int i = 0; i < 7; ++i)
            s = s.replace (juce::String::fromUTF8 (from[i]), to[i]);
        return " " + s.replaceCharacters ("_-()[]/.,", "         ") + " ";
    };
    const auto name = plain (trackName);
    isDrums = false;

    // Batería: va al canal 10 con un juego de batería
    struct Kit { const char* word; int kit; };
    static const Kit kits[] = { { "electric drum", 24 }, { "electronic drum", 24 }, { "808", 25 }, { "jazz drum", 32 },
                                { "brush", 40 }, { "drum", 0 }, { "drums", 0 }, { "kit", 0 }, { "bateria", 0 },
                                { "percussion", 0 }, { "percusion", 0 } };
    const bool melodicDrum = name.contains ("steel drum") || name.contains ("synth drum");
    for (auto& k : kits)
        if (! melodicDrum && (name.contains (juce::String (" ") + k.word) || name.contains (juce::String (k.word) + " ")))
        {
            isDrums = true;
            return k.kit;
        }

    // Instrumentos: lo más concreto primero ("french horn" antes que "horn")
    struct Word { const char* word; int program; };
    static const Word words[] = {
        { "electric grand", 2 }, { "honky", 3 }, { "electric piano", 4 }, { "e piano", 4 }, { "rhodes", 4 },
        { "piano electrico", 4 }, { "harpsichord", 6 }, { "clavecin", 6 }, { "clavinet", 7 }, { "bright piano", 1 },
        { "grand piano", 0 }, { "piano", 0 }, { "celesta", 8 }, { "glock", 9 }, { "music box", 10 },
        { "caja de musica", 10 }, { "vibraphone", 11 }, { "vibrafono", 11 }, { "marimba", 12 }, { "xylophone", 13 },
        { "xilofono", 13 }, { "tubular", 14 }, { "bells", 14 }, { "campanas", 14 }, { "dulcimer", 15 },
        { "church organ", 19 }, { "organo de iglesia", 19 }, { "rock organ", 18 }, { "organ", 16 }, { "organo", 16 },
        { "accordion", 21 }, { "acordeon", 21 }, { "harmonica", 22 }, { "armonica", 22 },
        { "nylon", 24 }, { "classical guitar", 24 }, { "guitarra clasica", 24 }, { "steel guitar", 25 },
        { "acoustic guitar", 25 }, { "jazz guitar", 26 }, { "clean guitar", 27 }, { "electric guitar", 27 },
        { "guitarra electrica", 27 }, { "overdrive", 29 }, { "distortion", 30 }, { "guitar", 25 }, { "guitarra", 25 },
        { "acoustic bass", 32 }, { "fretless", 35 }, { "slap", 36 }, { "synth bass", 38 }, { "electric bass", 33 },
        { "bajo electrico", 33 }, { "contrabass", 43 }, { "contrabajo", 43 }, { "double bass", 43 }, { "bass", 33 },
        { "bajo", 33 }, { "violin", 40 }, { "viola", 41 }, { "violoncello", 42 }, { "violonchelo", 42 }, { "cello", 42 },
        { "chelo", 42 }, { "tremolo", 44 }, { "pizz", 45 }, { "harp", 46 }, { "arpa", 46 }, { "timpani", 47 },
        { "timbal", 47 }, { "slow strings", 49 }, { "synth strings", 50 }, { "strings", 48 }, { "cuerdas", 48 },
        { "string", 48 }, { "choir", 52 }, { "coro", 52 }, { "aahs", 52 }, { "oohs", 53 }, { "voice", 53 }, { "voz", 53 },
        { "orchestra hit", 55 }, { "muted trumpet", 59 }, { "trumpet", 56 }, { "trompeta", 56 }, { "trombone", 57 },
        { "trombon", 57 }, { "tuba", 58 }, { "french horn", 60 }, { "english horn", 69 }, { "corno ingles", 69 },
        { "horn", 60 }, { "trompa", 60 }, { "synth brass", 62 }, { "brass", 61 }, { "metales", 61 },
        { "soprano sax", 64 }, { "alto sax", 65 }, { "tenor sax", 66 }, { "baritone sax", 67 }, { "sax", 65 },
        { "oboe", 68 }, { "bassoon", 70 }, { "fagot", 70 }, { "clarinet", 71 }, { "clarinete", 71 }, { "piccolo", 72 },
        { "flautin", 72 }, { "recorder", 74 }, { "flauta dulce", 74 }, { "pan flute", 75 }, { "zampona", 75 },
        { "bottle", 76 }, { "shakuhachi", 77 }, { "whistle", 78 }, { "silbido", 78 }, { "ocarina", 79 },
        { "flute", 73 }, { "flauta", 73 }, { "square", 80 }, { "saw", 81 }, { "lead", 81 }, { "warm pad", 89 },
        { "pad", 88 }, { "sitar", 104 }, { "banjo", 105 }, { "shamisen", 106 }, { "koto", 107 }, { "kalimba", 108 },
        { "bagpipe", 109 }, { "gaita", 109 }, { "fiddle", 110 }, { "steel drum", 114 }, { "woodblock", 115 },
        { "taiko", 116 }, { "synth drum", 118 } };
    for (auto& w : words)
        if (name.contains (juce::String (" ") + w.word))
            return w.program;
    return -1;
}
} // namespace ss
