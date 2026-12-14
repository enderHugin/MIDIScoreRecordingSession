// SampleInstrument.cpp
#include "SampleInstrument.h"

namespace ss
{
namespace
{
/** Lectura con límites: fuera del archivo, ceros (un archivo cortado no cuelga el programa). */
struct Bytes
{
    const juce::uint8* p = nullptr;
    size_t n = 0;
    juce::uint8 u8 (size_t at) const { return at < n ? p[at] : 0; }
    juce::int8 s8 (size_t at) const { return (juce::int8) u8 (at); }
    juce::uint16 le16 (size_t at) const { return (juce::uint16) (u8 (at) | (u8 (at + 1) << 8)); }
    juce::uint32 le32 (size_t at) const { return (juce::uint32) le16 (at) | ((juce::uint32) le16 (at + 2) << 16); }
    juce::uint16 be16 (size_t at) const { return (juce::uint16) ((u8 (at) << 8) | u8 (at + 1)); }
    juce::uint32 be32 (size_t at) const { return ((juce::uint32) be16 (at) << 16) | be16 (at + 2); }
    juce::String text (size_t at, size_t len) const
    {
        juce::String s;
        for (size_t i = 0; i < len && at + i < n && p[at + i] != 0; ++i)
            s += (juce::juce_wchar) (p[at + i] >= 32 ? p[at + i] : ' ');
        return s.trim();
    }
    bool has (size_t at, const char* tag) const
    {
        for (size_t i = 0; tag[i] != 0; ++i)
            if (u8 (at + i) != (juce::uint8) tag[i])
                return false;
        return true;
    }
};

enum class Pcm { S8, U8, S16LE, U16LE, S16BE, Delta8, Delta16 };

/** Muestras en bruto → canales de coma flotante. Estéreo "por bloques" = todo el canal izquierdo y luego el derecho. */
void readPcm (const Bytes& b, size_t at, int frames, int channels, Pcm format, juce::AudioBuffer<float>& out)
{
    frames = juce::jmax (0, frames);
    out.setSize (channels, frames);
    const bool wide = format == Pcm::S16LE || format == Pcm::U16LE || format == Pcm::S16BE || format == Pcm::Delta16;
    for (int ch = 0; ch < channels; ++ch)
    {
        auto* d = out.getWritePointer (ch);
        int acc = 0;
        for (int i = 0; i < frames; ++i)
        {
            const size_t pos = at + (size_t) (ch * frames + i) * (wide ? 2 : 1);
            float v = 0.0f;
            switch (format)
            {
                case Pcm::S8:    v = b.s8 (pos) / 128.0f; break;
                case Pcm::U8:    v = ((int) b.u8 (pos) - 128) / 128.0f; break;
                case Pcm::S16LE: v = (juce::int16) b.le16 (pos) / 32768.0f; break;
                case Pcm::U16LE: v = ((int) b.le16 (pos) - 32768) / 32768.0f; break;
                case Pcm::S16BE: v = (juce::int16) b.be16 (pos) / 32768.0f; break;
                case Pcm::Delta8:  acc = (juce::int8) (acc + b.s8 (pos)); v = acc / 128.0f; break;
                case Pcm::Delta16: acc = (juce::int16) (acc + (juce::int16) b.le16 (pos)); v = acc / 32768.0f; break;
            }
            d[i] = v;
        }
    }
}

SampleInstrument::Loop loopFromFlags (bool on, bool pingPong)
{
    return ! on ? SampleInstrument::Loop::Off : pingPong ? SampleInstrument::Loop::PingPong : SampleInstrument::Loop::Forward;
}

void clampLoops (SampleInstrument::Sample& s)
{
    const int n = s.length();
    auto fix = [n] (SampleInstrument::Loop& mode, int& a, int& b)
    {
        a = juce::jlimit (0, n, a);
        b = juce::jlimit (0, n, b);
        if (b - a < 2)
            mode = SampleInstrument::Loop::Off;
    };
    fix (s.loop, s.loopStart, s.loopEnd);
    fix (s.sustainLoop, s.sustainStart, s.sustainEnd);
    s.start = juce::jlimit (0, n, s.start);
    s.end = juce::jlimit (0, n, s.end);
}

//==============================================================================
// IFF 8SVX / 16SV (Amiga)
bool load8svx (const Bytes& b, SampleInstrument& out, juce::String& error)
{
    const bool wide = b.has (8, "16SV");
    size_t pos = 12;
    juce::uint32 oneShot = 0, repeat = 0, rate = 8363;
    int compression = 0;
    float vol = 1.0f;
    juce::String name;
    const juce::uint8* body = nullptr;
    size_t bodyLen = 0;
    while (pos + 8 <= b.n)
    {
        const auto len = b.be32 (pos + 4);
        const size_t data = pos + 8;
        if (b.has (pos, "VHDR"))
        {
            oneShot = b.be32 (data);
            repeat = b.be32 (data + 4);
            rate = b.be16 (data + 12);
            compression = b.u8 (data + 15);
            vol = juce::jlimit (0.0f, 1.0f, (float) b.be32 (data + 16) / 65536.0f);
            if (vol <= 0.0f) vol = 1.0f;
        }
        else if (b.has (pos, "NAME"))
            name = b.text (data, len);
        else if (b.has (pos, "BODY"))
        {
            body = b.p + juce::jmin (data, b.n);
            bodyLen = juce::jmin ((size_t) len, b.n - juce::jmin (data, b.n));
        }
        pos = data + len + (len & 1);
    }
    if (body == nullptr)
    {
        error = juce::String::fromUTF8 ("El archivo IFF no tiene sonido (BODY).");
        return false;
    }
    SampleInstrument::Sample s;
    s.name = name;
    s.rate = rate > 0 ? rate : 8363;
    s.volume = vol;
    s.bits = wide ? 16 : 8;
    if (compression == 1 && ! wide)
    {
        // Delta de Fibonacci: cada medio byte es un salto de esta tabla
        static const int table[16] = { -34, -21, -13, -8, -5, -3, -2, -1, 0, 1, 2, 3, 5, 8, 13, 21 };
        const int frames = bodyLen > 2 ? (int) (bodyLen - 2) * 2 : 0;
        s.data.setSize (1, frames);
        int x = bodyLen > 1 ? (juce::int8) body[1] : 0;
        for (int i = 0; i < frames; ++i)
        {
            const int byte = body[2 + i / 2];
            x = (juce::int8) (x + table[(i & 1) == 0 ? byte >> 4 : byte & 15]);
            s.data.setSample (0, i, x / 128.0f);
        }
    }
    else if (compression != 0)
    {
        error = juce::String::fromUTF8 ("Este IFF está comprimido de una forma que no se puede leer.");
        return false;
    }
    else
    {
        const Bytes body8 { body, bodyLen };
        int frames = (int) (bodyLen / (wide ? 2 : 1));
        // Con varias octavas, solo la primera
        if (oneShot + repeat > 0)
            frames = juce::jmin (frames, (int) (oneShot + repeat));
        readPcm (body8, 0, frames, 1, wide ? Pcm::S16BE : Pcm::S8, s.data);
    }
    if (repeat > 2)
    {
        s.loop = SampleInstrument::Loop::Forward;
        s.loopStart = (int) oneShot;
        s.loopEnd = (int) (oneShot + repeat);
    }
    clampLoops (s);
    out.samples.push_back (std::move (s));
    out.mapAllKeysTo (0);
    out.name = name;
    return true;
}

//==============================================================================
// Impulse Tracker: compresión IT 2.14 / 2.15
struct BitReader
{
    const juce::uint8* p; const juce::uint8* end;
    juce::uint32 buf = 0; int left = 0;
    juce::uint32 read (int n)
    {
        juce::uint32 v = 0;
        for (int i = 0; i < n; ++i)
        {
            if (left == 0)
            {
                buf = p < end ? *p++ : 0;
                left = 8;
            }
            v |= (buf & 1u) << i;
            buf >>= 1;
            --left;
        }
        return v;
    }
};

void itDecompress (const Bytes& b, size_t at, int frames, bool sixteen, bool it215, float* out)
{
    const juce::uint8* src = b.p + juce::jmin (at, b.n);
    const juce::uint8* fileEnd = b.p + b.n;
    int done = 0;
    while (done < frames && src + 2 <= fileEnd)
    {
        const int blockLen = src[0] | (src[1] << 8);
        src += 2;
        const juce::uint8* blockEnd = juce::jmin (src + blockLen, fileEnd);
        BitReader br { src, blockEnd };
        const int count = juce::jmin (frames - done, sixteen ? 0x4000 : 0x8000);
        int width = sixteen ? 17 : 9;
        int d1 = 0, d2 = 0;
        int i = 0;
        while (i < count && (br.p < blockEnd || br.left > 0))
        {
            juce::uint32 v = br.read (width);
            const int top = sixteen ? 16 : 8;
            bool isValue = true;
            if (width < 7)
            {
                if (v == (1u << (width - 1)))
                {
                    const int w = (int) br.read (sixteen ? 4 : 3) + 1;
                    width = w < width ? w : w + 1;
                    isValue = false;
                }
            }
            else if (width < top + 1)
            {
                const juce::uint32 border = ((sixteen ? 0xFFFFu : 0xFFu) >> (top + 1 - width)) - (sixteen ? 8u : 4u);
                if (v > border && v <= border + (sixteen ? 16u : 8u))
                {
                    const int w = (int) (v - border);
                    width = w < width ? w : w + 1;
                    isValue = false;
                }
            }
            else if (width == top + 1)
            {
                if (v & (1u << top))
                {
                    width = (int) (v + 1) & 0xFF;
                    isValue = false;
                }
            }
            else
            {
                // Ancho imposible: el archivo está mal; se para aquí
                break;
            }
            if (! isValue)
            {
                if (width < 1 || width > top + 1)
                    break;
                continue;
            }
            // Valor con signo de "width" bits
            int delta;
            if (width < top)
            {
                const int shift = 32 - width;
                delta = (int) (v << shift) >> shift;
            }
            else
                delta = sixteen ? (juce::int16) v : (juce::int8) v;
            if (sixteen)
            {
                d1 = (juce::int16) (d1 + delta);
                d2 = (juce::int16) (d2 + d1);
                out[done + i] = (it215 ? d2 : d1) / 32768.0f;
            }
            else
            {
                d1 = (juce::int8) (d1 + delta);
                d2 = (juce::int8) (d2 + d1);
                out[done + i] = (it215 ? d2 : d1) / 128.0f;
            }
            ++i;
        }
        done += count;
        src = blockEnd;
    }
}

/** Una muestra IMPS (en un .its, o dentro de un .iti) que empieza en `at`. */
bool readImps (const Bytes& b, size_t at, SampleInstrument::Sample& s, bool it215Allowed)
{
    if (! b.has (at, "IMPS"))
        return false;
    const int gvl = b.u8 (at + 17), flags = b.u8 (at + 18), vol = b.u8 (at + 19);
    const int cvt = b.u8 (at + 46), dfp = b.u8 (at + 47);
    s.name = b.text (at + 20, 26);
    if (s.name.isEmpty())
        s.name = b.text (at + 4, 12);
    const int frames = (int) juce::jmin<juce::uint32> (b.le32 (at + 48), 64u * 1024u * 1024u);
    s.rate = juce::jmax (1u, b.le32 (at + 60));
    s.rootNote = 60; // C-5 de Impulse Tracker = do central
    s.volume = juce::jlimit (0.0f, 2.0f, (vol / 64.0f) * (gvl / 64.0f));
    if (dfp & 128)
        s.pan = juce::jlimit (-1.0f, 1.0f, ((dfp & 127) - 32) / 32.0f);
    const bool sixteen = (flags & 2) != 0, stereo = (flags & 4) != 0, packed = (flags & 8) != 0;
    s.bits = sixteen ? 16 : 8;
    const size_t data = b.le32 (at + 72);
    const int channels = stereo ? 2 : 1;
    if ((flags & 1) == 0 || frames <= 0)
        s.data.setSize (1, 0);
    else if (packed)
    {
        s.data.setSize (channels, frames);
        s.data.clear();
        // Estéreo comprimido: un canal detrás del otro (se busca dónde acaba el primero leyendo sus bloques)
        size_t pos = data;
        for (int ch = 0; ch < channels; ++ch)
        {
            itDecompress (b, pos, frames, sixteen, it215Allowed && (cvt & 4) != 0, s.data.getWritePointer (ch));
            for (int done = 0; done < frames && pos + 2 <= b.n; done += sixteen ? 0x4000 : 0x8000)
                pos += 2 + b.le16 (pos);
        }
    }
    else
    {
        const bool isSigned = (cvt & 1) != 0;
        readPcm (b, data, frames, channels, sixteen ? (isSigned ? Pcm::S16LE : Pcm::U16LE) : (isSigned ? Pcm::S8 : Pcm::U8), s.data);
    }
    s.loop = loopFromFlags ((flags & 16) != 0, (flags & 64) != 0);
    s.loopStart = (int) b.le32 (at + 52);
    s.loopEnd = (int) b.le32 (at + 56);
    s.sustainLoop = loopFromFlags ((flags & 32) != 0, (flags & 128) != 0);
    s.sustainStart = (int) b.le32 (at + 64);
    s.sustainEnd = (int) b.le32 (at + 68);
    clampLoops (s);
    return true;
}

bool loadIts (const Bytes& b, SampleInstrument& out, juce::String& error)
{
    SampleInstrument::Sample s;
    if (! readImps (b, 0, s, true) || s.length() == 0)
    {
        error = juce::String::fromUTF8 ("El archivo ITS no tiene sonido.");
        return false;
    }
    out.name = s.name;
    out.samples.push_back (std::move (s));
    out.mapAllKeysTo (0);
    return true;
}

bool loadIti (const Bytes& b, SampleInstrument& out, juce::String& error)
{
    out.name = b.text (32, 26);
    if (out.name.isEmpty())
        out.name = b.text (4, 12);
    const int fade = b.le16 (20);
    const int numSamples = b.u8 (30);
    // Las muestras (cabeceras IMPS seguidas, detrás de la del instrumento)
    std::vector<int> index (100, -1);
    for (int i = 0; i < numSamples; ++i)
    {
        SampleInstrument::Sample s;
        if (readImps (b, 554 + (size_t) i * 80, s, true) && s.length() > 0)
        {
            index[(size_t) i] = (int) out.samples.size();
            out.samples.push_back (std::move (s));
        }
    }
    if (out.samples.empty())
    {
        error = juce::String::fromUTF8 ("El instrumento ITI no tiene sonidos.");
        return false;
    }
    // Teclado: para cada nota (0-119, C-0 a B-9), qué nota toca y con qué muestra
    for (int k = 0; k < 128; ++k)
    {
        const int n = juce::jmin (k, 119);
        const int note = b.u8 (64 + (size_t) n * 2), smp = b.u8 (65 + (size_t) n * 2);
        out.keyMap[(size_t) k] = smp >= 1 && smp <= 99 ? index[(size_t) smp - 1] : -1;
        out.keyNote[(size_t) k] = note < 120 ? note + (k - n) : k;
    }
    // Envolvente de volumen (ticks a 50 por segundo, el tempo normal)
    const size_t env = 304;
    const int eflags = b.u8 (env), num = juce::jmin<int> (25, b.u8 (env + 1));
    if ((eflags & 1) && num >= 2)
    {
        for (int i = 0; i < num; ++i)
            out.envelope.points.push_back ({ b.le16 (env + 7 + (size_t) i * 3) / 50.0f, juce::jlimit (0, 64, (int) b.u8 (env + 6 + (size_t) i * 3)) / 64.0f });
        if (eflags & 2) { out.envelope.loopStart = b.u8 (env + 2); out.envelope.loopEnd = b.u8 (env + 3); }
        if (eflags & 4) out.envelope.sustain = b.u8 (env + 4); // (bucle de sostenido: se usa su principio)
    }
    // Fundido al soltar: IT resta fade/1024 por tick
    out.fadeOut = fade * 50.0f / 1024.0f;
    out.gain = juce::jlimit (0.0f, 1.0f, b.u8 (24) / 128.0f);
    if (out.gain <= 0.0f) out.gain = 1.0f;
    return true;
}

//==============================================================================
// Scream Tracker 3: .s3i
bool loadS3i (const Bytes& b, SampleInstrument& out, juce::String& error)
{
    if (b.u8 (0) != 1)
    {
        error = juce::String::fromUTF8 ("Este S3I es un instrumento AdLib (FM), no un sonido grabado.");
        return false;
    }
    SampleInstrument::Sample s;
    s.name = b.text (0x30, 28);
    if (s.name.isEmpty()) s.name = b.text (1, 12);
    size_t data = (((size_t) b.u8 (0x0D) << 16) | b.le16 (0x0E)) * 16;
    if (data < 0x50 || data >= b.n) data = 0x50;
    const int frames = (int) juce::jmin<juce::uint32> (b.le32 (0x10), 64u * 1024u * 1024u);
    const int flags = b.u8 (0x1F);
    const bool sixteen = (flags & 4) != 0, stereo = (flags & 2) != 0;
    readPcm (b, data, frames, stereo ? 2 : 1, sixteen ? Pcm::U16LE : Pcm::U8, s.data);
    s.bits = sixteen ? 16 : 8;
    s.rate = juce::jmax (1u, b.le32 (0x20));
    s.rootNote = 60; // C-4 de Scream Tracker
    s.volume = juce::jlimit (0, 64, (int) b.u8 (0x1C)) / 64.0f;
    s.loop = (flags & 1) ? SampleInstrument::Loop::Forward : SampleInstrument::Loop::Off;
    s.loopStart = (int) b.le32 (0x14);
    s.loopEnd = (int) b.le32 (0x18);
    clampLoops (s);
    if (s.length() == 0)
    {
        error = juce::String::fromUTF8 ("El archivo S3I no tiene sonido.");
        return false;
    }
    out.name = s.name;
    out.samples.push_back (std::move (s));
    out.mapAllKeysTo (0);
    return true;
}

//==============================================================================
// FastTracker 2: .xi
bool loadXi (const Bytes& b, SampleInstrument& out, juce::String& error)
{
    out.name = b.text (21, 22);
    const int numSamples = juce::jmin<int> (16, b.le16 (296));
    // Envolvente de volumen: 12 puntos (tick, nivel 0-64)
    const int nvol = juce::jmin<int> (12, b.u8 (258));
    const int vtype = b.u8 (266);
    if ((vtype & 1) && nvol >= 2)
    {
        for (int i = 0; i < nvol; ++i)
            out.envelope.points.push_back ({ b.le16 (162 + (size_t) i * 4) / 50.0f, juce::jlimit (0, 64, (int) b.le16 (164 + (size_t) i * 4)) / 64.0f });
        if (vtype & 2) out.envelope.sustain = b.u8 (260);
        if (vtype & 4) { out.envelope.loopStart = b.u8 (261); out.envelope.loopEnd = b.u8 (262); }
    }
    out.fadeOut = b.le16 (272) * 50.0f / 65536.0f;

    struct Head { int bytes, loopStart, loopLen, type; SampleInstrument::Sample s; };
    std::vector<Head> heads;
    size_t pos = 298;
    for (int i = 0; i < numSamples; ++i, pos += 40)
    {
        Head h;
        h.bytes = (int) juce::jmin<juce::uint32> (b.le32 (pos), 256u * 1024u * 1024u);
        h.loopStart = (int) b.le32 (pos + 4);
        h.loopLen = (int) b.le32 (pos + 8);
        h.s.volume = juce::jlimit (0, 64, (int) b.u8 (pos + 12)) / 64.0f;
        const int fine = b.s8 (pos + 13);
        h.type = b.u8 (pos + 14);
        h.s.pan = juce::jlimit (-1.0f, 1.0f, ((int) b.u8 (pos + 15) - 128) / 128.0f);
        const int relative = b.s8 (pos + 16);
        h.s.name = b.text (pos + 18, 22);
        // Do central (C-4) suena a 8363 por segundo con nota relativa y afinación 0
        h.s.rate = 8363.0;
        h.s.rootNote = 60 - relative;
        h.s.tuneCents = fine * 100.0f / 128.0f;
        heads.push_back (std::move (h));
    }
    std::vector<int> index;
    for (auto& h : heads)
    {
        const bool sixteen = (h.type & 16) != 0, stereo = (h.type & 32) != 0;
        const int bytesPerFrame = (sixteen ? 2 : 1) * (stereo ? 2 : 1);
        const int frames = h.bytes / bytesPerFrame;
        readPcm (b, pos, frames, stereo ? 2 : 1, sixteen ? Pcm::Delta16 : Pcm::Delta8, h.s.data);
        pos += (size_t) h.bytes;
        h.s.bits = sixteen ? 16 : 8;
        const int unit = sixteen ? 2 : 1;
        h.s.loop = (h.type & 3) == 1 ? SampleInstrument::Loop::Forward : (h.type & 3) == 2 ? SampleInstrument::Loop::PingPong : SampleInstrument::Loop::Off;
        h.s.loopStart = h.loopStart / unit;
        h.s.loopEnd = (h.loopStart + h.loopLen) / unit;
        clampLoops (h.s);
        index.push_back (h.s.length() > 0 ? (int) out.samples.size() : -1);
        if (h.s.length() > 0)
            out.samples.push_back (std::move (h.s));
    }
    if (out.samples.empty())
    {
        error = juce::String::fromUTF8 ("El instrumento XI no tiene sonidos.");
        return false;
    }
    // Teclado: 96 notas (C-0 = MIDI 12)
    for (int k = 0; k < 128; ++k)
    {
        const int n = juce::jlimit (0, 95, k - 12);
        const int smp = b.u8 (66 + (size_t) n);
        out.keyMap[(size_t) k] = smp < (int) index.size() ? index[(size_t) smp] : -1;
        out.keyNote[(size_t) k] = k;
    }
    return true;
}

//==============================================================================
juce::AudioFormatManager& formats()
{
    static juce::AudioFormatManager m;
    static const bool ready = [] { m.registerBasicFormats(); return true; }();
    juce::ignoreUnused (ready);
    return m;
}

bool loadAudioFile (const juce::File& file, SampleInstrument::Sample& s, juce::String& error)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats().createReaderFor (file));
    if (reader == nullptr)
    {
        error = juce::String::fromUTF8 ("No se reconoce el formato de este archivo.");
        return false;
    }
    const auto frames = reader->lengthInSamples;
    if (frames <= 0 || frames > 60 * 60 * 48000)
    {
        error = juce::String::fromUTF8 ("El sonido está vacío o es demasiado largo (más de una hora).");
        return false;
    }
    const int channels = juce::jlimit (1, 2, (int) reader->numChannels);
    s.data.setSize (channels, (int) frames);
    reader->read (&s.data, 0, (int) frames, 0, true, channels > 1);
    s.rate = reader->sampleRate;
    s.bits = reader->bitsPerSample > 16 ? 24 : 16;
    s.name = file.getFileNameWithoutExtension();
    const auto& meta = reader->metadataValues;
    if (meta.containsKey ("MidiUnityNote"))
        s.rootNote = juce::jlimit (0, 127, meta["MidiUnityNote"].getIntValue());
    if (meta.containsKey ("MidiPitchFraction"))
        s.tuneCents = -(float) (meta["MidiPitchFraction"].getLargeIntValue() / 4294967296.0 * 100.0);
    if (meta["NumSampleLoops"].getIntValue() > 0)
    {
        const int type = meta["Loop0Type"].getIntValue();
        s.loop = type == 1 ? SampleInstrument::Loop::PingPong : type == 2 ? SampleInstrument::Loop::Backward : SampleInstrument::Loop::Forward;
        s.loopStart = meta["Loop0Start"].getIntValue();
        s.loopEnd = meta["Loop0End"].getIntValue() + 1; // en WAV el final es la última muestra del bucle
    }
    clampLoops (s);
    return true;
}
} // namespace

//==============================================================================
SampleInstrument::SampleInstrument()
{
    keyMap.fill (-1);
    for (int k = 0; k < 128; ++k)
        keyNote[(size_t) k] = k;
}

void SampleInstrument::mapAllKeysTo (int sampleIndex)
{
    keyMap.fill (sampleIndex);
    for (int k = 0; k < 128; ++k)
        keyNote[(size_t) k] = k;
}

juce::Range<int> SampleInstrument::keysOf (int sampleIndex) const
{
    int lo = -1, hi = -1;
    for (int k = 0; k < 128; ++k)
        if (keyMap[(size_t) k] == sampleIndex)
        {
            if (lo < 0) lo = k;
            hi = k;
        }
    return lo < 0 ? juce::Range<int>() : juce::Range<int> (lo, hi + 1);
}

void SampleInstrument::setKeys (int sampleIndex, int lowKey, int highKey)
{
    for (int k = 0; k < 128; ++k)
    {
        if (keyMap[(size_t) k] == sampleIndex)
            keyMap[(size_t) k] = -1;
        if (k >= lowKey && k <= highKey)
        {
            keyMap[(size_t) k] = sampleIndex;
            keyNote[(size_t) k] = k;
        }
    }
}

juce::String SampleInstrument::fileFilter()
{
    return "*.muestras;*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.iff;*.8svx;*.16sv;*.s3i;*.xi;*.its;*.iti";
}

bool SampleInstrument::loadSample (const juce::File& file, Sample& out, juce::String& error)
{
    SampleInstrument inst;
    if (! load (file, inst, error))
        return false;
    out = std::move (inst.samples.front());
    if (out.name.isEmpty())
        out.name = file.getFileNameWithoutExtension();
    return true;
}

bool SampleInstrument::load (const juce::File& file, SampleInstrument& out, juce::String& error)
{
    out = SampleInstrument();
    juce::MemoryBlock mb;
    if (! file.loadFileAsData (mb) || mb.getSize() < 4)
    {
        error = juce::String::fromUTF8 ("No se pudo leer el archivo.");
        return false;
    }
    const Bytes b { (const juce::uint8*) mb.getData(), mb.getSize() };
    const auto ext = file.getFileExtension().toLowerCase();
    bool ok;
    if (b.has (0, "MSRS-MUESTRAS"))
        return fromMemory (mb.getData(), mb.getSize(), out); // un instrumento de muestras guardado (.muestras)
    if (b.has (0, "FORM") && (b.has (8, "8SVX") || b.has (8, "16SV")))
        ok = load8svx (b, out, error);
    else if (b.has (0, "IMPI"))
        ok = loadIti (b, out, error);
    else if (b.has (0, "IMPS"))
        ok = loadIts (b, out, error);
    else if (b.has (0, "Extended Instrument"))
        ok = loadXi (b, out, error);
    else if (ext == ".s3i" || b.has (0x4C, "SCRS") || b.has (0x4C, "SCRI"))
        ok = loadS3i (b, out, error);
    else
    {
        Sample s;
        ok = loadAudioFile (file, s, error);
        if (ok)
        {
            out.samples.push_back (std::move (s));
            out.mapAllKeysTo (0);
        }
    }
    if (! ok)
        return false;
    for (auto& s : out.samples)
        if (s.name.isEmpty())
            s.name = file.getFileNameWithoutExtension();
    if (out.name.isEmpty())
        out.name = file.getFileNameWithoutExtension();
    return true;
}

//==============================================================================
namespace
{
const char* loopName (SampleInstrument::Loop l)
{
    switch (l)
    {
        case SampleInstrument::Loop::Forward:  return "adelante";
        case SampleInstrument::Loop::PingPong: return "idaYVuelta";
        case SampleInstrument::Loop::Backward: return "atras";
        default: return "no";
    }
}
SampleInstrument::Loop loopFrom (const juce::String& s)
{
    if (s == "adelante") return SampleInstrument::Loop::Forward;
    if (s == "idaYVuelta") return SampleInstrument::Loop::PingPong;
    if (s == "atras") return SampleInstrument::Loop::Backward;
    return SampleInstrument::Loop::Off;
}
const char* magic = "MSRS-MUESTRAS-1";
}

juce::MemoryBlock SampleInstrument::toMemory() const
{
    juce::XmlElement root ("Muestras");
    root.setAttribute ("name", name);
    root.setAttribute ("gain", gain);
    root.setAttribute ("attack", attack);
    root.setAttribute ("decay", decay);
    root.setAttribute ("sustain", sustain);
    root.setAttribute ("release", release);
    root.setAttribute ("fadeOut", fadeOut);
    juce::StringArray map, notes;
    for (int k = 0; k < 128; ++k)
    {
        map.add (juce::String (keyMap[(size_t) k]));
        notes.add (juce::String (keyNote[(size_t) k]));
    }
    root.setAttribute ("keys", map.joinIntoString (","));
    root.setAttribute ("notes", notes.joinIntoString (","));
    if (envelope.active())
    {
        auto* e = root.createNewChildElement ("Env");
        juce::StringArray pts;
        for (auto& p : envelope.points)
            pts.add (juce::String (p.first, 4) + ":" + juce::String (p.second, 4));
        e->setAttribute ("points", pts.joinIntoString (";"));
        e->setAttribute ("sustain", envelope.sustain);
        e->setAttribute ("loopStart", envelope.loopStart);
        e->setAttribute ("loopEnd", envelope.loopEnd);
    }
    juce::MemoryOutputStream audio;
    for (auto& s : samples)
    {
        auto* x = root.createNewChildElement ("S");
        x->setAttribute ("name", s.name);
        x->setAttribute ("rate", s.rate);
        x->setAttribute ("root", s.rootNote);
        x->setAttribute ("tune", s.tuneCents);
        x->setAttribute ("volume", s.volume);
        x->setAttribute ("pan", s.pan);
        x->setAttribute ("start", s.start);
        x->setAttribute ("end", s.end);
        x->setAttribute ("loop", loopName (s.loop));
        x->setAttribute ("loopStart", s.loopStart);
        x->setAttribute ("loopEnd", s.loopEnd);
        x->setAttribute ("susLoop", loopName (s.sustainLoop));
        x->setAttribute ("susStart", s.sustainStart);
        x->setAttribute ("susEnd", s.sustainEnd);
        x->setAttribute ("bits", s.bits);
        x->setAttribute ("frames", s.length());
        x->setAttribute ("channels", s.data.getNumChannels());
        // El sonido, en FLAC (sin pérdida); la frecuencia de verdad va en "rate"
        juce::MemoryBlock flac;
        {
            juce::FlacAudioFormat format;
            std::unique_ptr<juce::AudioFormatWriter> w (format.createWriterFor (new juce::MemoryOutputStream (flac, false), 44100.0,
                                                                                 (unsigned int) juce::jmax (1, s.data.getNumChannels()),
                                                                                 s.bits > 16 ? 24 : 16, {}, 5));
            if (w != nullptr && s.length() > 0)
                w->writeFromAudioSampleBuffer (s.data, 0, s.length());
        }
        audio.writeInt ((int) flac.getSize());
        audio.write (flac.getData(), flac.getSize());
    }
    juce::MemoryOutputStream out;
    out.write (magic, strlen (magic));
    const auto xml = root.toString (juce::XmlElement::TextFormat().singleLine().withoutHeader());
    out.writeInt ((int) xml.getNumBytesAsUTF8());
    out.write (xml.toRawUTF8(), xml.getNumBytesAsUTF8());
    out.write (audio.getData(), audio.getDataSize());
    return out.getMemoryBlock();
}

bool SampleInstrument::fromMemory (const void* data, size_t size, SampleInstrument& out)
{
    out = SampleInstrument();
    juce::MemoryInputStream in (data, size, false);
    const auto magicLen = strlen (magic);
    if (size < magicLen + 4 || memcmp (data, magic, magicLen) != 0)
        return false;
    in.setPosition ((juce::int64) magicLen);
    const int xmlLen = in.readInt();
    if (xmlLen <= 0 || (size_t) xmlLen > size)
        return false;
    juce::MemoryBlock xmlData;
    in.readIntoMemoryBlock (xmlData, xmlLen);
    auto root = juce::parseXML (xmlData.toString());
    if (root == nullptr || ! root->hasTagName ("Muestras"))
        return false;
    out.name = root->getStringAttribute ("name");
    out.gain = (float) root->getDoubleAttribute ("gain", 1.0);
    out.attack = (float) root->getDoubleAttribute ("attack", 0.002);
    out.decay = (float) root->getDoubleAttribute ("decay", 0.0);
    out.sustain = (float) root->getDoubleAttribute ("sustain", 1.0);
    out.release = (float) root->getDoubleAttribute ("release", 0.25);
    out.fadeOut = (float) root->getDoubleAttribute ("fadeOut", 0.0);
    const auto map = juce::StringArray::fromTokens (root->getStringAttribute ("keys"), ",", {});
    const auto notes = juce::StringArray::fromTokens (root->getStringAttribute ("notes"), ",", {});
    for (int k = 0; k < 128; ++k)
    {
        out.keyMap[(size_t) k] = k < map.size() ? map[k].getIntValue() : -1;
        out.keyNote[(size_t) k] = k < notes.size() ? notes[k].getIntValue() : k;
    }
    if (auto* e = root->getChildByName ("Env"))
    {
        for (auto& p : juce::StringArray::fromTokens (e->getStringAttribute ("points"), ";", {}))
            out.envelope.points.push_back ({ p.upToFirstOccurrenceOf (":", false, false).getFloatValue(),
                                             p.fromFirstOccurrenceOf (":", false, false).getFloatValue() });
        out.envelope.sustain = e->getIntAttribute ("sustain", -1);
        out.envelope.loopStart = e->getIntAttribute ("loopStart", -1);
        out.envelope.loopEnd = e->getIntAttribute ("loopEnd", -1);
    }
    for (auto* x : root->getChildWithTagNameIterator ("S"))
    {
        Sample s;
        s.name = x->getStringAttribute ("name");
        s.rate = x->getDoubleAttribute ("rate", 44100.0);
        s.rootNote = x->getIntAttribute ("root", 60);
        s.tuneCents = (float) x->getDoubleAttribute ("tune");
        s.volume = (float) x->getDoubleAttribute ("volume", 1.0);
        s.pan = (float) x->getDoubleAttribute ("pan");
        s.start = x->getIntAttribute ("start");
        s.end = x->getIntAttribute ("end");
        s.loop = loopFrom (x->getStringAttribute ("loop"));
        s.loopStart = x->getIntAttribute ("loopStart");
        s.loopEnd = x->getIntAttribute ("loopEnd");
        s.sustainLoop = loopFrom (x->getStringAttribute ("susLoop"));
        s.sustainStart = x->getIntAttribute ("susStart");
        s.sustainEnd = x->getIntAttribute ("susEnd");
        s.bits = x->getIntAttribute ("bits", 16);
        const int frames = x->getIntAttribute ("frames"), channels = juce::jlimit (1, 2, x->getIntAttribute ("channels", 1));
        const int len = in.readInt();
        if (len < 0 || len > in.getNumBytesRemaining())
            return false;
        juce::MemoryBlock flac;
        in.readIntoMemoryBlock (flac, len);
        s.data.setSize (channels, frames);
        s.data.clear();
        juce::FlacAudioFormat format;
        std::unique_ptr<juce::AudioFormatReader> r (format.createReaderFor (new juce::MemoryInputStream (flac, false), true));
        if (r != nullptr && frames > 0)
            r->read (&s.data, 0, juce::jmin (frames, (int) r->lengthInSamples), 0, true, channels > 1);
        clampLoops (s);
        out.samples.push_back (std::move (s));
    }
    return true;
}

bool SampleInstrument::saveWav (const Sample& s, const juce::File& file)
{
    juce::StringPairArray meta;
    meta.set ("MidiUnityNote", juce::String (s.rootNote));
    if (s.loop != Loop::Off)
    {
        meta.set ("NumSampleLoops", "1");
        meta.set ("Loop0Type", s.loop == Loop::PingPong ? "1" : s.loop == Loop::Backward ? "2" : "0");
        meta.set ("Loop0Start", juce::String (s.loopStart));
        meta.set ("Loop0End", juce::String (s.loopEnd - 1));
    }
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), s.rate,
                                                                     (unsigned int) juce::jmax (1, s.data.getNumChannels()),
                                                                     s.bits > 16 ? 24 : 16, meta, 0));
    return w != nullptr && w->writeFromAudioSampleBuffer (s.data, 0, s.length());
}

//==============================================================================
void SampleInstrument::reverse (Sample& s)
{
    const int n = s.length();
    s.data.reverse (0, n);
    auto flip = [n] (int& a, int& b) { const int na = n - b, nb = n - a; a = na; b = nb; };
    flip (s.loopStart, s.loopEnd);
    flip (s.sustainStart, s.sustainEnd);
    if (s.end > s.start)
        flip (s.start, s.end);
}

void SampleInstrument::normalise (Sample& s)
{
    const float peak = s.data.getMagnitude (0, s.length());
    if (peak > 0.0001f)
        s.data.applyGain (0.98f / peak);
}

void SampleInstrument::trim (Sample& s)
{
    const int a = s.start, b = s.playEnd();
    if (a <= 0 && b >= s.length())
        return;
    juce::AudioBuffer<float> cut (s.data.getNumChannels(), juce::jmax (0, b - a));
    for (int ch = 0; ch < cut.getNumChannels(); ++ch)
        cut.copyFrom (ch, 0, s.data, ch, a, cut.getNumSamples());
    s.data = std::move (cut);
    auto move = [a] (int& v) { v -= a; };
    move (s.loopStart); move (s.loopEnd); move (s.sustainStart); move (s.sustainEnd);
    s.start = 0;
    s.end = 0;
    clampLoops (s);
}

void SampleInstrument::fade (Sample& s, bool in)
{
    const int a = s.start, b = s.playEnd();
    if (b - a < 2)
        return;
    for (int ch = 0; ch < s.data.getNumChannels(); ++ch)
        s.data.applyGainRamp (ch, a, b - a, in ? 0.0f : 1.0f, in ? 1.0f : 0.0f);
}
} // namespace ss
