// SoundFontStore.cpp
#include "SoundFontStore.h"
#include "../util/AppLog.h"
#include "../util/ReadFile.h"
#include <cstring>
#include <juce_cryptography/juce_cryptography.h>
#include <juce_events/juce_events.h>
#include <mutex>

namespace ss::soundfonts
{
namespace
{
std::mutex lock;
juce::File folder, configured; // configured: el de Configuración, si no es el de serie, y su huella
juce::String configuredId;
std::map<juce::String, std::weak_ptr<const gmmap::Font>> fonts; // por archivo
std::set<juce::String> busy, bad;
std::map<juce::String, std::vector<std::function<void()>>> waiting; // (hilo de mensajes)
std::map<juce::String, juce::File> found; // (se pregunta en cada dibujo del mezclador: sin ir al disco cada vez)

/** Las huellas vienen también de obras ajenas y acaban en un nombre de archivo: solo cifras. */
bool validId (const juce::String& id) { return id.length() == 24 && id.containsOnly ("0123456789abcdef"); }

juce::File wholeFile (const juce::String& id)
{
    if (folder == juce::File() || ! validId (id)) return {};
    const auto files = folder.getChildFile (id).findChildFiles (juce::File::findFiles, false, "*.sf2");
    return files.isEmpty() ? juce::File() : files[0];
}

juce::File partFile (const juce::String& part)
{
    return folder == juce::File() || ! validId (part) ? juce::File() : folder.getChildFile ("obras").getChildFile (part + ".sf2");
}

juce::File newWholeFile (const juce::String& id, const juce::String& name)
{
    auto legal = juce::File::createLegalFileName (juce::File::createFileWithoutCheckingPath (name).getFileNameWithoutExtension()).trim();
    if (legal.isEmpty()) legal = "SF2";
    return folder.getChildFile (id).getChildFile (legal + ".sf2");
}

bool writeWhole (const juce::File& f, const juce::MemoryBlock& data)
{
    if (! f.getParentDirectory().createDirectory()) return false;
    juce::TemporaryFile temp (f);
    return temp.getFile().replaceWithData (data.getData(), data.getSize()) && temp.overwriteTargetFileWithTemporary();
}

void forgetFiles()
{
    const std::lock_guard<std::mutex> g (lock);
    found.clear();
    bad.clear();
}

void tell()
{
    if (gmmap::onSoundFontChanged()) gmmap::onSoundFontChanged()();
}
} // namespace

Ref refOf (const SynthPatch& p) { return p.generalMidi ? Ref { p.soundFont, p.soundFontName, p.soundFontPart } : Ref(); }
void putRef (SynthPatch& p, const Ref& r) { p.soundFont = r.id; p.soundFontName = r.name; p.soundFontPart = r.part; }

void setFolder (const juce::File& f)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        folder = f;
    }
    forgetFiles();
}

juce::File fileOf (const Ref& r)
{
    if (r.empty()) return {};
    const std::lock_guard<std::mutex> g (lock);
    if (auto it = found.find (r.key()); it != found.end()) return it->second;
    auto f = wholeFile (r.id);
    if (f == juce::File() && r.id == configuredId && configured.existsAsFile()) f = configured;
    if (f == juce::File())
        if (const auto p = partFile (r.part); p.existsAsFile()) f = p;
    return found[r.key()] = f;
}

bool isWhole (const Ref& r)
{
    const auto f = fileOf (r);
    if (f == juce::File()) return false;
    const std::lock_guard<std::mutex> g (lock);
    return f.getParentDirectory().getFileName() == r.id || f == configured;
}

void alsoFind (const juce::File& file)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        if (file == configured) return;
        configured = file;
        configuredId.clear();
        found.clear();
    }
    if (file == juce::File()) return;
    juce::Thread::launch ([file]
    {
        const auto id = idOf (file);
        juce::MessageManager::callAsync ([file, id]
        {
            {
                const std::lock_guard<std::mutex> g (lock);
                if (file != configured) return;
                configuredId = id;
            }
            forgetFiles();
            tell();
        });
    });
}

juce::String idOfConfigured()
{
    const std::lock_guard<std::mutex> g (lock);
    return configuredId;
}

bool isPrint (const juce::String& s) { return validId (s); }

std::vector<Item> list()
{
    std::vector<Item> out;
    const std::lock_guard<std::mutex> g (lock);
    if (folder == juce::File()) return out;
    for (auto& d : folder.findChildFiles (juce::File::findDirectories, false))
        if (const auto f = wholeFile (d.getFileName()); f != juce::File())
            out.push_back ({ { d.getFileName(), f.getFileName(), {} }, f.getSize() });
    std::sort (out.begin(), out.end(), [] (const Item& a, const Item& b) { return a.ref.name.compareNatural (b.ref.name) < 0; });
    return out;
}

void remove (const Ref& r)
{
    {
        const std::lock_guard<std::mutex> g (lock);
        if (const auto f = wholeFile (r.id); f != juce::File())
        {
            f.deleteFile();
            f.getParentDirectory().deleteFile(); // (vacía)
        }
    }
    forgetFiles();
    tell();
}

std::shared_ptr<const gmmap::Font> loaded (const Ref& r)
{
    const auto f = fileOf (r);
    if (f == juce::File()) return nullptr;
    const std::lock_guard<std::mutex> g (lock);
    auto it = fonts.find (f.getFullPathName());
    return it != fonts.end() ? it->second.lock() : nullptr;
}

bool loading (const Ref& r)
{
    const auto f = fileOf (r);
    const std::lock_guard<std::mutex> g (lock);
    return f != juce::File() && busy.count (f.getFullPathName()) > 0;
}

void need (const Ref& r)
{
    const auto f = fileOf (r);
    if (f == juce::File() || loaded (r) != nullptr) return;
    const auto path = f.getFullPathName();
    {
        const std::lock_guard<std::mutex> g (lock);
        if (bad.count (path) > 0 || ! busy.insert (path).second) return;
    }
    juce::Thread::launch ([f, path]
    {
        juce::MemoryBlock data;
        std::shared_ptr<const gmmap::Font> font;
        if (readWholeFile (f, data)) font = gmmap::readFont (data.getData(), data.getSize());
        juce::MessageManager::callAsync ([font, path]
        {
            {
                const std::lock_guard<std::mutex> g (lock);
                busy.erase (path);
                if (font != nullptr) fonts[path] = font;
                else                 bad.insert (path);
            }
            if (font == nullptr) applog::write ("SF2 de una pista: no se pudo abrir " + path);
            const auto calls = std::exchange (waiting[path], {});
            for (auto& f : calls) f();
            tell(); // (las pistas que lo esperan se lo quedan ahora)
        });
    });
}

void whenReady (const Ref& r, std::function<void()> then)
{
    const auto f = fileOf (r);
    if (f != juce::File() && loaded (r) == nullptr)
    {
        need (r);
        if (loading (r))
        {
            waiting[f.getFullPathName()].push_back (std::move (then));
            return;
        }
    }
    then();
}

void import (const juce::File& file, std::function<void (juce::String, Ref)> done)
{
    juce::Thread::launch ([file, done = std::move (done)]
    {
        juce::MemoryBlock data;
        juce::String error;
        Ref ref;
        std::shared_ptr<const gmmap::Font> font;
        juce::File kept;
        if (! readWholeFile (file, data))
            error = txt ("No se pudo leer ") + file.getFullPathName();
        else if (font = gmmap::readFont (data.getData(), data.getSize()); font == nullptr || (font->melodic.empty() && font->drums.empty()))
            error = file.getFileName() + txt (" no es un SoundFont (.sf2) que se pueda abrir.");
        else
        {
            ref = { idOf (data), file.getFileName(), {} };
            kept = wholeFile (ref.id); // (sin el cerrojo: escribir 50 MB pararía a quien pregunte entre tanto)
            if (kept == juce::File())
            {
                kept = newWholeFile (ref.id, ref.name);
                if (! writeWhole (kept, data)) error = txt ("No se pudo guardar en la carpeta del programa (¿sin espacio?): ") + kept.getFullPathName();
            }
            ref.name = kept.getFileName();
        }
        juce::MessageManager::callAsync ([done, error, ref, font, kept]
        {
            forgetFiles();
            if (error.isEmpty())
            {
                const std::lock_guard<std::mutex> g (lock);
                fonts[kept.getFullPathName()] = font;
            }
            if (done) done (error, ref);
            if (error.isEmpty()) tell(); // (y las que lo echaban en falta)
        });
    });
}

void keepFrom (const std::vector<CarriedSoundFont>& carried)
{
    for (auto& c : carried)
    {
        const auto print = idOf (c.data);
        if (print != (c.part.isNotEmpty() ? c.part : c.id) || ! validId (c.id))
        {
            applog::write ("SF2 de la obra: " + c.name + " no es el que dice ser");
            continue;
        }
        const std::lock_guard<std::mutex> g (lock);
        if (folder == juce::File() || wholeFile (c.id) != juce::File()) continue; // (ya está, y entero)
        const auto f = c.part.isNotEmpty() ? partFile (c.part) : newWholeFile (c.id, c.name);
        if (! f.existsAsFile() && ! writeWhole (f, c.data)) applog::write ("SF2 de la obra: no se pudo guardar " + f.getFullPathName());
    }
    forgetFiles();
}

juce::String idOf (const juce::MemoryBlock& data) { return juce::SHA256 (data).toHexString().substring (0, 24); }

juce::String idOf (const juce::File& f)
{
    static std::map<juce::String, juce::String> known;
    static std::mutex own;
    const auto key = f.getFullPathName() + "|" + juce::String (f.getSize()) + "|" + juce::String (f.getLastModificationTime().toMilliseconds());
    {
        const std::lock_guard<std::mutex> g (own);
        if (auto it = known.find (key); it != known.end()) return it->second;
    }
    juce::MemoryBlock data;
    if (! readWholeFile (f, data)) return {};
    const auto id = idOf (data);
    const std::lock_guard<std::mutex> g (own);
    return known[key] = id;
}

//============================================================================== recortar un SF2
namespace
{
struct Chunk { const juce::uint8* data = nullptr; size_t size = 0; };
juce::uint32 u32 (const juce::uint8* p) { return juce::ByteOrder::littleEndianInt (p); }
juce::uint16 u16 (const juce::uint8* p) { return juce::ByteOrder::littleEndianShort (p); }
bool is (const juce::uint8* p, const char* id) { return std::memcmp (p, id, 4) == 0; }

/** Los trozos de una lista RIFF, por su nombre. */
std::map<juce::String, Chunk> chunksIn (const juce::uint8* p, size_t size)
{
    std::map<juce::String, Chunk> out;
    for (size_t at = 0; at + 8 <= size;)
    {
        const size_t length = u32 (p + at + 4);
        if (length > size - at - 8) break;
        auto name = juce::String::fromUTF8 (reinterpret_cast<const char*> (p + at), 4);
        if (name == "LIST" && length >= 4) name = "LIST-" + juce::String::fromUTF8 (reinterpret_cast<const char*> (p + at + 8), 4);
        const size_t skip = name.startsWith ("LIST-") ? 4 : 0;
        out[name] = { p + at + 8 + skip, length - skip };
        at += 8 + length + (length & 1);
    }
    return out;
}

void writeChunk (juce::MemoryOutputStream& out, const char* name, const juce::MemoryBlock& data)
{
    out.write (name, 4);
    out.writeInt ((int) data.getSize());
    out << data;
    if ((data.getSize() & 1) != 0) out.writeByte (0);
}

void writeList (juce::MemoryOutputStream& out, const char* name, const juce::MemoryBlock& inside)
{
    juce::MemoryBlock all (name, 4);
    all.append (inside.getData(), inside.getSize());
    writeChunk (out, "LIST", all);
}

/** Los tramos (bags) de un preset o de un instrumento, con sus moduladores y generadores. */
struct Zones
{
    Chunk bag, mod, gen;
    size_t bags() const { return bag.size / 4; }
};

constexpr int genInstrument = 41, genSample = 53;
} // namespace

bool cut (const juce::MemoryBlock& whole, const std::set<std::pair<int, int>>& wanted, juce::MemoryBlock& out)
{
    const auto* p = static_cast<const juce::uint8*> (whole.getData());
    if (whole.getSize() < 12 || ! is (p, "RIFF") || ! is (p + 8, "sfbk")) return false;
    const auto lists = chunksIn (p + 12, whole.getSize() - 12);
    if (lists.count ("LIST-sdta") == 0 || lists.count ("LIST-pdta") == 0) return false;
    auto sdta = chunksIn (lists.at ("LIST-sdta").data, lists.at ("LIST-sdta").size);
    auto pdta = chunksIn (lists.at ("LIST-pdta").data, lists.at ("LIST-pdta").size);
    for (auto* name : { "phdr", "pbag", "pmod", "pgen", "inst", "ibag", "imod", "igen", "shdr" })
        if (pdta.count (name) == 0) return false;
    const auto smpl = sdta["smpl"];
    const Chunk phdr = pdta["phdr"], inst = pdta["inst"], shdr = pdta["shdr"];
    const Zones presetZones { pdta["pbag"], pdta["pmod"], pdta["pgen"] }, instZones { pdta["ibag"], pdta["imod"], pdta["igen"] };

    juce::MemoryOutputStream newPhdr, newInst, newShdr, newSmpl;
    struct Out { juce::MemoryOutputStream bag, mod, gen; } newPreset, newInstrument;
    std::vector<int> instruments, samples; // los de antes, en su orden nuevo
    std::map<int, int> newOf[2];           // de antes -> nuevo (instrumentos, muestras)
    const auto number = [&newOf] (int which, std::vector<int>& list, int old)
    {
        auto [it, added] = newOf[which].try_emplace (old, (int) list.size());
        if (added) list.push_back (old);
        return it->second;
    };
    // Copia los tramos [from, to) cambiando el número de lo que tocan (el instrumento o la muestra)
    const auto copyZones = [&] (const Zones& z, Out& o, size_t from, size_t to, int target, int which, std::vector<int>& list)
    {
        if (to < from || to >= z.bags()) return false; // (tras el último hay siempre uno de cierre)
        for (size_t b = from; b < to; ++b)
        {
            const size_t gen0 = u16 (z.bag.data + b * 4), mod0 = u16 (z.bag.data + b * 4 + 2);
            const size_t gen1 = u16 (z.bag.data + b * 4 + 4), mod1 = u16 (z.bag.data + b * 4 + 6);
            if (gen1 < gen0 || mod1 < mod0 || gen1 * 4 > z.gen.size || mod1 * 10 > z.mod.size) return false;
            o.bag.writeShort ((short) (o.gen.getDataSize() / 4));
            o.bag.writeShort ((short) (o.mod.getDataSize() / 10));
            if (mod1 > mod0) o.mod.write (z.mod.data + mod0 * 10, (mod1 - mod0) * 10);
            for (size_t g = gen0; g < gen1; ++g)
            {
                const int oper = u16 (z.gen.data + g * 4), amount = u16 (z.gen.data + g * 4 + 2);
                o.gen.writeShort ((short) oper);
                o.gen.writeShort ((short) (oper == target ? number (which, list, amount) : amount));
            }
        }
        return true;
    };

    // Los instrumentos pedidos, en su orden (por banco y número: el primero sigue siendo el primero)
    const size_t numPresets = phdr.size / 38;
    int kept = 0;
    for (size_t i = 0; i + 1 < numPresets; ++i)
    {
        const auto* h = phdr.data + i * 38;
        if (wanted.count ({ u16 (h + 22), u16 (h + 20) }) == 0) continue;
        newPhdr.write (h, 24);
        newPhdr.writeShort ((short) (newPreset.bag.getDataSize() / 4));
        newPhdr.write (h + 26, 12);
        if (! copyZones (presetZones, newPreset, u16 (h + 24), u16 (h + 38 + 24), genInstrument, 0, instruments)) return false;
        ++kept;
    }
    if (kept == 0) return false;
    const size_t numInst = inst.size / 22;
    for (size_t k = 0; k < instruments.size(); ++k)
    {
        const auto i = (size_t) instruments[k];
        if (i + 1 >= numInst) return false;
        const auto* h = inst.data + i * 22;
        newInst.write (h, 20);
        newInst.writeShort ((short) (newInstrument.bag.getDataSize() / 4));
        if (! copyZones (instZones, newInstrument, u16 (h + 20), u16 (h + 22 + 20), genSample, 1, samples)) return false;
    }
    // Las muestras (y la pareja de las estéreo)
    const size_t numSamples = shdr.size / 46, total = smpl.size / 2;
    for (size_t k = 0; k < samples.size(); ++k)
    {
        const auto i = (size_t) samples[k];
        if (i + 1 >= numSamples) return false;
        const auto* h = shdr.data + i * 46;
        const size_t start = u32 (h + 20), end = u32 (h + 24), loopA = u32 (h + 28), loopB = u32 (h + 32);
        const int link = u16 (h + 42), type = u16 (h + 44);
        if ((type & 0x10) != 0) return false; // comprimidas (SF3): se guarda entero
        const bool rom = (type & 0x8000) != 0;
        const bool paired = (type & 14) != 0 && (size_t) link + 1 < numSamples;
        const size_t at = newSmpl.getDataSize() / 2;
        if (! rom)
        {
            if (start > end || end > total) return false;
            // (algo más allá del final: hay bucles que lo pasan por unas pocas) y los 46 ceros que pide el formato
            const size_t stop = juce::jmin (total, juce::jmax (end, loopB <= total ? loopB : end) + 8);
            newSmpl.write (smpl.data + start * 2, (stop - start) * 2);
            newSmpl.writeRepeatedByte (0, 46 * 2);
        }
        const auto moved = [&] (size_t x) { return rom ? (int) x : (int) (juce::int64) ((juce::int64) x - (juce::int64) start + (juce::int64) at); };
        newShdr.write (h, 20);
        newShdr.writeInt (moved (start));
        newShdr.writeInt (moved (end));
        newShdr.writeInt (moved (loopA));
        newShdr.writeInt (moved (loopB));
        newShdr.write (h + 36, 6);
        newShdr.writeShort ((short) (paired ? number (1, samples, link) : 0));
        newShdr.writeShort ((short) type);
    }
    // Los de cierre
    const auto closeBags = [] (Out& o)
    {
        o.bag.writeShort ((short) (o.gen.getDataSize() / 4));
        o.bag.writeShort ((short) (o.mod.getDataSize() / 10));
        o.gen.writeRepeatedByte (0, 4);
        o.mod.writeRepeatedByte (0, 10);
    };
    const auto closeName = [] (juce::MemoryOutputStream& o, const char* name) { char full[20] = {}; std::memcpy (full, name, 3); o.write (full, 20); };
    closeName (newPhdr, "EOP");
    newPhdr.writeRepeatedByte (0, 4);
    newPhdr.writeShort ((short) (newPreset.bag.getDataSize() / 4));
    newPhdr.writeRepeatedByte (0, 12);
    closeName (newInst, "EOI");
    newInst.writeShort ((short) (newInstrument.bag.getDataSize() / 4));
    closeName (newShdr, "EOS");
    newShdr.writeRepeatedByte (0, 26);
    closeBags (newPreset);
    closeBags (newInstrument);
    if (newPreset.gen.getDataSize() / 4 > 65535 || newInstrument.gen.getDataSize() / 4 > 65535) return false;

    juce::MemoryOutputStream sampleList, dataList, riff;
    writeChunk (sampleList, "smpl", newSmpl.getMemoryBlock());
    for (auto& [name, data] : std::initializer_list<std::pair<const char*, const juce::MemoryOutputStream*>> {
             { "phdr", &newPhdr }, { "pbag", &newPreset.bag }, { "pmod", &newPreset.mod }, { "pgen", &newPreset.gen }, { "inst", &newInst },
             { "ibag", &newInstrument.bag }, { "imod", &newInstrument.mod }, { "igen", &newInstrument.gen }, { "shdr", &newShdr } })
        writeChunk (dataList, name, data->getMemoryBlock());
    riff.write ("sfbk", 4);
    if (auto it = lists.find ("LIST-INFO"); it != lists.end())
        writeList (riff, "INFO", { it->second.data, it->second.size }); // (su autor y su licencia, con él)
    writeList (riff, "sdta", sampleList.getMemoryBlock());
    writeList (riff, "pdta", dataList.getMemoryBlock());
    juce::MemoryOutputStream file;
    writeChunk (file, "RIFF", riff.getMemoryBlock());
    out = file.getMemoryBlock();
    return true;
}
} // namespace ss::soundfonts
