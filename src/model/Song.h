// Song.h
#pragma once
#include <juce_core/juce_core.h>
#include <cstdint>
#include <vector>
#include <map>
#include <functional>
#include <memory>
#include <array>

namespace ss
{
/** Texto con acentos o eñes (los literales del código fuente están en UTF-8). */
inline juce::String txt (const char* utf8) { return juce::String::fromUTF8 (utf8); }

/** Resolución interna: pulsos por negra. */
constexpr int kPPQ = 480;

/** Claves como en Midisoft (sol, fa, sol 8va, fa 8va) más el gran pentagrama de piano. */
enum class Clef { Treble = 0, Bass = 1, Grand = 2, Treble8va = 3, Bass8va = 4, Alto = 5, Tenor = 6,
                  Treble8vb = 7, Bass8vb = 8,  // 8vb: suenan una octava por debajo de lo escrito
                  Percussion = 9, PercussionLine = 10 }; // la neutra, con cinco líneas o con una (Track::percussion)
inline bool isPercussion (Clef c) noexcept { return c == Clef::Percussion || c == Clef::PercussionLine; }

/** Octava de una clave: +1 (8va, suena más aguda), -1 (8vb, más grave) o 0. */
inline int clefOctave (Clef c) noexcept
{
    return c == Clef::Treble8va || c == Clef::Bass8va ? 1 : c == Clef::Treble8vb || c == Clef::Bass8vb ? -1 : 0;
}
/** La misma clave sin octava (sol o fa), o tal cual si no es de sol ni de fa. */
inline Clef clefWithoutOctave (Clef c) noexcept
{
    switch (c)
    {
        case Clef::Treble8va: case Clef::Treble8vb: return Clef::Treble;
        case Clef::Bass8va:   case Clef::Bass8vb:   return Clef::Bass;
        default: return c;
    }
}
/** Clave de sol o de fa con la octava pedida (las de do no tienen versión 8va/8vb). */
inline Clef clefWithOctave (Clef c, int octave) noexcept
{
    const Clef plain = clefWithoutOctave (c);
    if (plain == Clef::Treble) return octave > 0 ? Clef::Treble8va : octave < 0 ? Clef::Treble8vb : Clef::Treble;
    if (plain == Clef::Bass)   return octave > 0 ? Clef::Bass8va   : octave < 0 ? Clef::Bass8vb   : Clef::Bass;
    return c;
}
inline constexpr int kNumClefs = 9; // (las que se guardan como clave; la de percusión va aparte)

/** Compás (2/4, 3/4, 6/8...). */
struct TimeSig
{
    int num = 4, den = 4;
    int ticks() const noexcept { return num * kPPQ * 4 / den; }
    int beat() const noexcept { return kPPQ * 4 / den; }
    bool operator== (const TimeSig& o) const noexcept { return num == o.num && den == o.den; }
    bool operator!= (const TimeSig& o) const noexcept { return ! (*this == o); }
};

/** Articulaciones de una nota (se pueden combinar: staccato + tenuto = portato). */
namespace art
{
    enum : int { Staccato = 1, Tenuto = 2, Accent = 4, Marcato = 8, Staccatissimo = 16 };
}

struct Note
{
    uint32_t id = 0;
    int start = 0;       // en ticks
    int length = kPPQ;   // duración escrita, en ticks
    int pitch = 60;      // número MIDI
    int velocity = 90;   // velocidad de ataque (note on)
    int velocityOff = 64;
    /** La fuerza original, como vino tocada (de un MIDI); -1: no hay. Nunca se pierde: de ella se vuelven
        a leer las dinámicas con otro ajuste, y contra ella se mide la pérdida. */
    int played = -1;
    int fill = 100;      // % de la duración que suena (staccato < 100 <= legato)
    int articulation = 0; // art::Staccato | art::Tenuto ... (se ven y suenan)
    bool gliss = false;  // glissando hasta la nota siguiente (se ve la línea y suena el deslizamiento)
    bool unsure = false; // al importar: el archivo no decía cuánto dura (se quita al cambiarle la duración)
    int spelling = 0;    // 0 = automática, +1 = con sostenidos, -1 = con bemoles; 8...12 = alteración exacta (bb ... ##)
    /** Percusión: la duración con la que vino de un MIDI o del teclado. Mientras siga siendo la suya, es la de
        un golpe, que no dice con qué figura se escribe: se le pone la que cabe (percussion::write). */
    int hit = -1;

    int end() const noexcept { return start + length; }
    int soundingLength() const noexcept { return juce::jmax (1, length * fill / 100); }
};

/** Eventos MIDI que no son notas (lista MIDI): controladores, cambios de programa, etc. */
struct MidiEvent
{
    enum class Type { Controller = 0, ProgramChange, ChannelAftertouch, KeyAftertouch, PitchBend };

    uint32_t id = 0;
    int tick = 0;
    Type type = Type::Controller;
    int data1 = 0; // controlador, programa, nota o valor (según el tipo)
    int data2 = 0; // valor
};

/** Cambio de clave en un compás (a partir de ahí, en ese pentagrama). Solo claves de un pentagrama. */
struct ClefChange
{
    int measure = 0;
    int staff = 0;               // 0 = superior (o único), 1 = inferior del gran pentagrama
    Clef clef = Clef::Treble;    // Treble, Bass, Treble8va o Bass8va
};

/** Indicaciones de la partitura que también suenan: dinámicas, reguladores y pedal. */
struct Mark
{
    enum class Type { Dynamic = 0, Crescendo, Decrescendo, PedalDown, PedalUp, Slur };
    uint32_t id = 0;
    int tick = 0;
    Type type = Type::Dynamic;
    int value = 4;  // dinámica: índice en kDynamics; reguladores y ligaduras de expresión: longitud en ticks
    /** Dinámicas y reguladores: solo representa lo leído, no tiene efecto (bajo una dinámica así, las
        notas suenan con su fuerza tal cual). Al cambiarlo pasa a mandar (Project::changeMark). */
    bool showOnly = false;
    /** Extra: leído de lo tocado, pero una partitura impresa no lo llevaría (un cambio pasajero, el pedal
        de cada compás cuando ya se ha visto el patrón). Se ve atenuado, o no se ve (PlayingRead::show). */
    bool extra = false;
    bool spans() const noexcept { return type == Type::Crescendo || type == Type::Decrescendo || type == Type::Slur; }
};

/** ppp ... fff: nombre y factor de velocidad (64 = la velocidad escrita de la nota). */
struct DynamicLevel { const char* name; int velocity; };
inline constexpr DynamicLevel kDynamics[] = { { "ppp", 20 }, { "pp", 32 }, { "p", 44 }, { "mp", 56 },
                                              { "mf", 70 }, { "f", 86 }, { "ff", 104 }, { "fff", 122 } };
inline constexpr int kNumDynamics = 8;

/** Lectura de lo tocado: cómo se leen las dinámicas de un MIDI (ver dynamicsFromPlaying). De cada obra
    (se guarda en la sesión); los valores de partida, de cada usuario. */
struct PlayingRead
{
    /** Qué manda sobre el sonido: 0 desactivado (el archivo en crudo, sin leer); 1 se leen y se escriben,
        pero ninguno manda (suena el original); 2 mandan los normales (los que llevaría una partitura), los
        extra solo informan; 3 mandan todos. */
    int level = 2;
    int show = 1;          // qué se ve: 0 solo los normales (como una partitura impresa); 1 también los extra, atenuados
    int keep = 100;        // cuánto del original conserva cada nota como matiz, en %: 100 exacto, 0 solo los símbolos
    bool operator== (const PlayingRead& o) const noexcept { return level == o.level && show == o.show && keep == o.keep; }
    bool operator!= (const PlayingRead& o) const noexcept { return ! (*this == o); }
};

/** Acentos del compás al tocar: el tiempo fuerte algo más fuerte, el semifuerte un poco, lo que cae
    a contratiempo algo más suave. Lo tocado a mano ya los lleva; las notas escritas a mano (todas con la
    misma fuerza) suenan planas sin ellos. Los ajustes son de cada usuario (Reproducir > Acentos del compás) y
    cada pista puede decir sí o no por su cuenta. */
namespace metric
{
    enum Kind { Strong = 0, Semi, Weak, Offbeat, numKinds };
    struct Settings
    {
        /** 0 nunca, 1 solo en las pistas escritas a mano (todas sus notas a la misma fuerza), 2 en todas. */
        int mode = 0;
        std::array<int, numKinds> percent { { 12, 6, 0, -6 } }; // cuánto más (o menos) fuerte, en %
    };
    /** Los de este usuario (los pone la interfaz desde las opciones; los usan el sonido y la exportación). */
    Settings& settings() noexcept;
}

/** Una sílaba de la letra, en el tick de la nota que la canta. Si acaba en '-', la palabra sigue
    en la nota siguiente (se dibuja un guion entre las dos). */
struct Lyric
{
    uint32_t id = 0;
    int tick = 0;
    juce::String text;
};

/** Tipo de la línea divisoria al principio de un compás. */
enum class Barline { Single = 0, Double, Final, Dashed, RepeatStart, RepeatEnd, RepeatBoth };

/** Cómo se escribe un sonido de percusión: en qué paso del pentagrama (0, la línea de abajo), con qué cabeza
    (percussion::Head) y si es de los pies (plica hacia abajo). */
struct DrumLook
{
    int step = 5, head = 0;
    bool feet = false;
    bool operator== (const DrumLook& o) const noexcept { return step == o.step && head == o.head && feet == o.feet; }
};

struct Track
{
    uint32_t id = 0;
    juce::String name;
    Clef clef = Clef::Treble;
    /** Percusión: 5 o 1, las líneas de su pentagrama de percusión; 0, no es de percusión (y va con su clave,
        que se conserva por si se vuelve a ella). */
    int percussion = 0;
    std::map<int, DrumLook> drumLooks; // los sonidos que en esta pista se escriben de otra manera que de fábrica
    int channel = 1;
    float volume = 0.8f;
    float pan = 0.0f;   // -1 izquierda ... +1 derecha
    int reverb = 40;    // 0..127 (controlador 91)
    int chorus = 0;     // 0..127 (controlador 93)
    bool mute = false;
    bool solo = false;
    bool record = false;
    /** Color propio de la pista (transparente = ninguno). En el mezclador se funde con el del tema
        según colourBlend (modo de fusión, como en los programas de dibujo) y colourAmount (0-100 %);
        en la partitura se ve como una franja junto al nombre. */
    juce::uint32 colour = 0;   // ARGB; 0 = sin color
    int colourBlend = 0;
    int colourAmount = 60;
    bool hasColour() const noexcept { return (colour >> 24) != 0; }
    std::vector<Note> notes;       // ordenadas por inicio y altura
    std::vector<MidiEvent> events; // ordenados por tick
    std::vector<ClefChange> clefChanges; // ordenados por compás
    std::vector<Mark> marks;             // ordenadas por tick
    std::vector<Lyric> lyrics;           // letra, ordenada por tick

    /** Salida: vacía = instrumento de la pista (plugin o sintetizador interno);
        si no, identificador de un puerto MIDI (p. ej. "Microsoft GS Wavetable Synth"). */
    juce::String midiOutput;
    juce::String midiOutputName;
    /** Entrada: vacía = la de siempre (todos los teclados, a la pista elegida); si no, los nombres de uno o
        más dispositivos MIDI de entrada: la pista suena y graba solo lo que llega de ellos, esté elegida o no
        y a la vez que las demás (dos teclados, cada uno en su pista). Lo de esos dispositivos ya no va a la
        elegida ni a ninguna otra: un teclado toca una sola pista. Lo que llega se toca por el canal de la pista
        (sea cual sea el del teclado). */
    juce::StringArray midiInputs;
    /** Qué aparato es cada uno (y la salida, con la clave midiOutputKey): sus identificadores, uno por cada equipo donde
        se ha usado, el último primero. El nombre lo reparte cada equipo (SMK25, SMK25-2...) y no basta para volver a
        encontrarlo. Lo pone al día MidiKeyboards::settle. */
    std::map<juce::String, juce::StringArray> midiIds;
    /** Lo que se toca en esta pista llega transpuesto: octavas y semitonos (se suman a los del teclado). Las notas se
        guardan como suenan. En percusión no: cada tecla es un sonido. */
    int inputOctaves = 0, inputSemitones = 0;
    bool transposesInput() const noexcept { return percussion == 0 && channel != 10; }
    static constexpr const char* midiOutputKey = "\t"; // (ningún aparato se llama así)
    /** Se le está asignando un teclado ahora (su ventana, sin aplicar todavía): es suyo aunque lo tenga otra. No se guarda. */
    bool claimsInputs = false;
    int program = 0;      // programa General MIDI (0-127); -1 = no enviar
    int bank = 0;
    bool gsBankSelect = true;

    // Solo se usan al guardar/abrir. El instrumento "vivo" está en el motor de audio.
    juce::String pluginXml;
    juce::MemoryBlock pluginState;
    juce::String synthPatch;  // sonido del sintetizador interno (JSON), si lo usa

    /** Efectos de inserción (plugins VST3 de efecto tras el instrumento), también solo al guardar/abrir. */
    struct InsertEffect
    {
        int slot = 0;
        juce::String pluginXml;
        juce::MemoryBlock state;
        bool bypass = false;
    };
    static constexpr int numInserts = 8;
    std::vector<InsertEffect> inserts;

    void sortNotes();
    void sortEvents();
    Note* findNote (uint32_t noteId);
    const Note* findNote (uint32_t noteId) const;

    /** 0 = pentagrama superior (o único), 1 = inferior del gran pentagrama. */
    int staffForPitch (int pitch) const noexcept { return numStaves() == 2 && pitch < 60 ? 1 : 0; }
    int numStaves() const noexcept { return clef == Clef::Grand && percussion == 0 ? 2 : 1; }
    /** La clave con la que se ve (la de percusión, si lo es), y ponerla. */
    Clef shownClef() const noexcept { return percussion == 0 ? clef : percussion == 1 ? Clef::PercussionLine : Clef::Percussion; }
    void setShownClef (Clef c) noexcept
    {
        percussion = c == Clef::Percussion ? 5 : c == Clef::PercussionLine ? 1 : 0;
        if (percussion == 0) clef = c;
    }
    bool usesMidiOutput() const noexcept { return midiOutput.isNotEmpty(); }

    /** Clave de un pentagrama en un compás (teniendo en cuenta los cambios). */
    Clef clefFor (int staff, int measure) const noexcept;
    /** Clave de un pentagrama al empezar la pista (sin cambios). */
    Clef baseClef (int staff) const noexcept;
    static int displayOffsetFor (Clef c) noexcept { return -12 * clefOctave (c); }
    void sortMarks();
    /** Sílaba en ese tick (nullptr si no hay). */
    const Lyric* lyricAt (int tick) const noexcept;
    /** Pone (o, con texto vacío, quita) la sílaba de ese tick. */
    void setLyric (int tick, const juce::String& text, uint32_t newId);

    // Letra como una sucesión de "huecos", uno por cada momento en que empieza alguna nota
    // (más allá de la última nota, huecos de negra: ahí esperan las sílabas que sobran).
    std::vector<int> onsetTicks() const;
    static int lyricSlotOf (int tick, const std::vector<int>& onsets) noexcept;
    static int slotTick (int slot, const std::vector<int>& onsets) noexcept;
    /** Corre las sílabas desde 'fromTick' (incluida) 'steps' notas (+ adelante, - atrás). Si caen
        sobre una sílaba que se queda, se juntan en la misma nota con ‿. */
    void shiftLyrics (int fromTick, int steps, const std::function<uint32_t()>& newId);
    /** Borra la sílaba de ese tick y trae una nota atrás las que vienen después. */
    void deleteLyricRipple (int tick, const std::function<uint32_t()>& newId);
    /** Pone las sílabas desde la nota de 'fromTick', una por nota ("" = nota sin sílaba).
        replace: quita la letra que hubiera desde ahí; si no, la corre hacia delante. */
    void placeLyrics (int fromTick, const juce::StringArray& syllables, bool replace, const std::function<uint32_t()>& newId);
    void setClefChange (int staff, int measure, Clef c); // si coincide con la clave anterior, se quita
    /** Velocidad con la que suena una nota. Con una dinámica (y sus reguladores), ella da el nivel y la
        fuerza de la nota lo matiza respecto a la fuerza típica de la pista: la nota a la fuerza típica
        suena justo a la dinámica, y las demás un poco por encima o por debajo (cuánto: nuance, en %, de la sesión;
        con 50, el doble de fuerte suena un 41 % más), así que ff y fff no se pisan y lo tocado se sigue notando. Sin dinámica,
        suena como está. Después, el acento y el marcato, y 'extra' (los acentos del compás, que dependen
        del compás: ver Song::playedVelocity). typical: typicalVelocity(), si ya se sabe (-1: la calcula). */
    int playedVelocity (const Note& n, double extra = 1.0, int typical = -1, int nuance = 50, const Track* dynamics = nullptr) const noexcept;
    /** Sus dinámicas son las de otra pista (su id; 0: las suyas): la mano izquierda de un piano sigue las
        de la derecha, que se escriben una sola vez, entre los dos pentagramas. */
    uint32_t dynamicsOf = 0;
    /** La fuerza de referencia de la pista: la que suena justo a la dinámica. Se saca del MIDI al abrirlo
        (la mediana de sus notas) y se guarda en la sesión; se puede cambiar (Dinámicas y fuerza...).
        -1: sin fijar, la mediana de sus notas en cada momento (las escritas a mano, y sesiones de antes). */
    int referenceVelocity = -1;
    /** La de referencia: la fijada o, si no hay, la mediana de sus notas (sin notas, 64). */
    int typicalVelocity() const;
    /** Sacada de sus notas: la mediana (la fuerza más habitual) o la media (sin notas, 64). */
    int deducedVelocity (bool mean) const;
    /** Acentos del compás: -1 como diga Opciones, 0 no, 1 sí. */
    int metricAccents = -1;
    /** Escrita a mano: todas sus notas con la misma fuerza (lo tocado nunca sale así). */
    bool handWritten() const noexcept;
    /** El nivel de las dinámicas en ese punto (en la escala de kDynamics: 20 = ppp ... 122 = fff), con
        los reguladores: de la dinámica donde empiezan a la siguiente escrita, y después se quedan en lo
        alcanzado hasta la siguiente dinámica. -1 si la pista no tiene ni dinámicas ni reguladores. */
    double dynamicLevelAt (int tick) const noexcept;
    /** Cuánto suena una nota: su "duración que suena", con articulaciones, ligadura de expresión y glissando. */
    int playedLength (const Note& n) const noexcept;
    /** Dentro de una ligadura de expresión (y no es su última nota): suena ligada a la siguiente. */
    bool underSlur (const Note& n) const noexcept;
    /** Nota a la que llega el glissando (la siguiente que empieza después, la más cercana en altura). */
    const Note* glissTarget (const Note& n) const noexcept;
    /** Pedal pisado en este tick (según las marcas Ped. y *). */
    bool pedalDownAt (int tick) const noexcept;
};

/** Un tramo de la partitura tal como se toca (las repeticiones hacen que se repitan tramos). */
struct PlaySegment
{
    int scoreStart = 0, scoreEnd = 0; // en ticks de la partitura
    int perfStart = 0;                // dónde empieza al tocarlo (ticks de la interpretación)
    bool jumpsAfter = false;          // después se salta a otro sitio (repetición)
};

/** Un SF2 dentro del archivo de la obra: la huella del original, su nombre y, si es un recorte con lo que se usa, la suya. */
struct CarriedSoundFont
{
    juce::String id, name, part;
    juce::MemoryBlock data;
};

/** El sonido de la obra tal como sonaba en el equipo de quien la hizo (con sus instrumentos y
    efectos), grabado en MP3 y guardado con la sesión: así suena igual en cualquier equipo, cada nota
    en su momento (va de la mano de la partitura por las marcas de tiempo). */
struct RenderedSound
{
    juce::MemoryBlock mp3;
    double sampleRate = 48000.0;
    int block = 512;               // cada cuántas muestras hay una marca de tiempo
    std::vector<double> ticks;     // posición de reproducción (tick) al principio de cada bloque
    std::vector<uint32_t> tracks;  // las pistas que suenan en él (las demás suenan aparte, aquí)
    juce::String signature;        // huella de lo que suena: si la obra cambia, deja de valer
    float gain = 1.0f;             // lo que se bajó para no recortar (al sonar se devuelve)
    int delay = 0;                 // muestras que el MP3 añade al principio
    bool external = false;         // una grabación de fuera (MuseScore, un intérprete): suena siempre, aunque aquí estén los instrumentos
    double seconds() const noexcept { return sampleRate > 0 ? (double) ticks.size() * block / sampleRate : 0.0; }
    /** Muestra (a sampleRate) que corresponde a un tick de reproducción. */
    double sampleAt (double tick) const noexcept;
};

/** Huella de todo lo que cambia cómo suenan esas pistas (notas, dinámicas, mezcla, instrumento,
    tempo, repeticiones...). No cuentan los nombres, los colores ni la letra. */
/** La huella de lo que suena (para saber si lo grabado sigue valiendo). external: una grabación de fuera
    (MuseScore, un intérprete): solo cuenta la estructura (compases, repeticiones); ni los instrumentos, ni la
    mezcla, ni las notas (corregir una nota de la partitura no cambia lo que se grabó). */
juce::String soundSignature (const struct Song& song, const std::vector<uint32_t>& tracks, bool external = false);

struct Song
{
    double tempo = 100.0;
    /** Cambios de tempo a lo largo de la obra (el mapa de tempo): desde ese tick, esas negras por
        minuto; antes del primero, `tempo`. Los «escritos» se ven en la partitura (♩ = 120); los de
        la interpretación (el rubato de una grabación: uno por pulso), no: solo suenan. */
    struct TempoChange { double bpm = 100.0; bool written = true; };
    std::map<int, TempoChange> tempoChanges;
    /** Lectura del tempo de lo tocado (ver tempoFromPlaying). Los símbolos leídos: el ♩= de cada sección, rit.,
        accel., a tempo y calderones (kind: agogics::Mark::Kind); length y amount, de rit. y accel. (lo que duran
        y el tempo al que llegan, respecto al de su sección). extra y showOnly, como en las dinámicas. */
    struct TempoMark
    {
        uint32_t id = 0;
        int tick = 0, kind = 0, length = 0;
        double bpm = 0.0, amount = 1.0;
        juce::String text;
        bool extra = false, showOnly = false;
    };
    std::vector<TempoMark> tempoMarks;
    /** El tempo original, como se tocó (nunca se pierde), y el rubato de cada pulso: cuánto se aparta del
        tempo que dan los símbolos que mandan. Con ellos, tempoChanges es lo que resulta (símbolos × rubato). */
    std::map<int, TempoChange> playedTempo;
    double playedTempoBase = 0.0;
    std::map<int, double> rubato;
    /** Negras por minuto en ese tick (sin la velocidad de la barra). */
    double tempoAt (int tick) const noexcept
    {
        auto it = tempoChanges.upper_bound (tick);
        return it == tempoChanges.begin() ? tempo : std::prev (it)->second.bpm;
    }
    /** Segundos desde el principio de la partitura hasta ese tick (sin repeticiones ni la barra). */
    double secondsAt (int tick) const noexcept;
    /** La velocidad de reproducción de la barra (1 = 100 %): se guarda con la obra, para que al abrirla
        suene (y la barra diga «Tempo ...») como se dejó. */
    double playbackScale = 1.0;
    int timeSigNum = 4;
    int timeSigDen = 4;
    int keyFifths = 0; // -7..7 (bemoles negativos, sostenidos positivos)
    /** Bucle (como los localizadores de Nuendo), en ticks de la partitura. loopEnd <= loopStart = sin bucle
        (si loopStart >= 0 y no hay final, está a medio marcar). Va aparte de las repeticiones. */
    int loopStart = -1, loopEnd = -1;
    bool hasLoop() const noexcept { return loopStart >= 0 && loopEnd > loopStart; }
    std::vector<Track> tracks;
    std::vector<Track::InsertEffect> masterInserts; // efectos de inserción del master (sobre toda la mezcla)
    std::map<int, Barline> barlines; // clave: compás que empieza en esa barra (0 = la primera)
    juce::String themeJson;          // tema con el que se guardó la obra (JSON, con su imagen)
    juce::String layoutJson;         // disposición de la ventana al guardarla (paleta, mezclador, tamaños)
    juce::String lyricFontName;      // fuente de la letra (vacío = la de siempre)
    int lyricFontSize = 100;         // tamaño de la letra, en % del normal
    /** Su sonido grabado (vacío = no tiene). Compartido entre copias (deshacer): no cambia una vez hecho. */
    std::shared_ptr<const RenderedSound> rendered;
    /** Solo en los guardados automáticos y las copias de seguridad: su sonido grabado está aparte, en ese archivo
        (pesa varios MB: no se escribe en cada uno). Vacío en una obra guardada por el usuario. */
    juce::String soundRef;
    /** Los sonidos dentro del archivo: -1 sin decidir (no van), 0 no, 1 solo los instrumentos que usa, 2 los SF2 enteros.
        (Las muestras y los sonidos FM van siempre: son de la pista.) */
    int carrySounds = -1;
    /** Los SF2 que trae el archivo, recién abierto (la ventana principal los guarda aparte y lo vacía). */
    std::shared_ptr<const std::vector<CarriedSoundFont>> carried;
    bool keepRendered = false;       // guardarla siempre con su sonido grabado (se graba al guardar si hace falta)
    /** Cuánto matiza la fuerza de cada nota a la dinámica escrita, en %: 0 todas justo a la dinámica;
        50 el doble de fuerte que la de referencia suena un 41 % más; 100 el doble. Se guarda en la sesión. */
    int dynamicsNuance = 50;
    PlayingRead reading;             // cómo se han leído (y se vuelven a leer) las dinámicas de lo tocado
    /** ¿Lo grabado sigue siendo lo que hay (nada de lo que suena en él ha cambiado)? */
    bool renderedValid() const;
    /** Lo grabado cubre justo las pistas que se graban ahora (ni una añadida ni una quitada). Una grabación
        de fuera (MuseScore, un intérprete) no lo necesita: es el sonido de la obra aunque se añadan pistas. */
    bool renderedCoversAllTracks() const;
    bool lyricBold = false, lyricItalic = false;
    uint32_t nextId = 1;

    uint32_t newId() noexcept { return nextId++; }
    // --- Compases (el del principio, más los cambios de compás a mitad de la partitura) ---
    std::map<int, TimeSig> meterChanges; // clave: compás (>0) desde el que rige
    TimeSig baseTimeSig() const noexcept { return { timeSigNum, timeSigDen }; }
    TimeSig timeSigAt (int measure) const noexcept;
    int measureStart (int measure) const noexcept;               // tick donde empieza
    int measureLength (int measure) const noexcept { return timeSigAt (measure).ticks(); }
    int measureAt (int tick) const noexcept;                      // compás que contiene el tick
    int beatAt (int tick) const noexcept { return timeSigAt (measureAt (tick)).beat(); }
    /** Ajusta al principio del compás más cercano. */
    int nearestBarline (int tick) const noexcept;
    /** Qué tiempo es ese tick: fuerte (el primero del compás), semifuerte (la mitad en 4/4 y 12/8; donde
        empieza el segundo grupo en 5 y 7), débil (los demás tiempos) o a contratiempo (entre tiempos). */
    metric::Kind metricKindAt (int tick) const noexcept;
    /** ¿Lleva esta pista los acentos del compás? (lo que diga la pista, o las opciones) */
    bool metricAccentsOn (const Track& t) const noexcept;
    /** Lo que hace falta de una pista para saber cómo suena cada nota (se calcula una vez por pista). */
    struct PlayContext
    {
        int typical = 64;    // la fuerza de referencia de la pista (Track::typicalVelocity)
        bool metric = false; // lleva los acentos del compás (metricAccentsOn)
        int nuance = 50;     // cuánto matiza la fuerza de cada nota (dynamicsNuance)
        const Track* dynamics = nullptr; // la pista cuyas dinámicas mandan en esta (nullptr: las suyas)
    };
    PlayContext playContext (const Track& t) const;
    /** Velocidad con la que suena una nota: la de la pista (dinámicas, reguladores, acentos) y, si los
        lleva, los acentos del compás. */
    int playedVelocity (const Track& t, const Note& n, const PlayContext& c) const noexcept;

    // Atajos para el compás del principio (o el que rige en un tick)
    int ticksPerMeasure() const noexcept { return timeSigNum * kPPQ * 4 / timeSigDen; }
    int ticksPerBeat() const noexcept { return kPPQ * 4 / timeSigDen; }
    int endTick() const;
    int numMeasures() const noexcept
    {
        const int end = endTick();
        const int m = measureAt (juce::jmax (0, end - 1));
        return juce::jmax (1, end > measureStart (m) ? m + 1 : m);
    }

    Track* findTrack (uint32_t trackId);
    int indexOfTrack (uint32_t trackId) const;
    const Track* findTrack (uint32_t trackId) const { for (auto& t : tracks) if (t.id == trackId) return &t; return nullptr; }
    Track& addTrack (const juce::String& name, Clef clef);
    Barline barlineAt (int measure) const noexcept;
    /** Orden en que se toca la partitura, con las repeticiones desarrolladas. */
    std::vector<PlaySegment> playOrder() const;
    /** "Compás:Tiempo:Tick" como en el contador de Midisoft (empezando en 1:1:0). */
    juce::String formatPosition (int tick) const;
};
} // namespace ss
