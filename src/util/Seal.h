// Seal.h
#pragma once
#include <juce_cryptography/juce_cryptography.h>
#include <array>
#include <cstring>
#include <random>

/** Cifrar para tus otros dispositivos lo que se guarda en un sitio público: ChaCha20 (RFC 8439) y, encima, un sello
    HMAC-SHA256 (nadie puede cambiarlo sin que se note). La clave sale de la clave de la cuenta, que es la misma en
    todos los dispositivos conectados con el QR. */
namespace ss::seal
{
using Key = std::array<juce::uint8, 32>;

inline Key sha256 (const void* data, size_t size)
{
    const auto raw = juce::SHA256 (data, size).getRawData();
    Key k {};
    memcpy (k.data(), raw.getData(), juce::jmin (k.size(), raw.getSize()));
    return k;
}

inline Key hmac (const void* key, size_t keySize, std::initializer_list<std::pair<const void*, size_t>> parts)
{
    std::array<juce::uint8, 64> block {};
    if (keySize > 64) { const auto h = sha256 (key, keySize); memcpy (block.data(), h.data(), 32); }
    else              memcpy (block.data(), key, keySize);
    juce::MemoryBlock inner;
    size_t total = 64;
    for (auto& p : parts) total += p.second;
    inner.ensureSize (total);
    juce::MemoryOutputStream in (inner, false);
    for (auto b : block) in.writeByte ((char) (b ^ 0x36));
    for (auto& p : parts) in.write (p.first, p.second);
    in.flush();
    const auto h = sha256 (inner.getData(), inner.getSize());
    std::array<juce::uint8, 96> outer {};
    for (size_t i = 0; i < 64; ++i) outer[i] = (juce::uint8) (block[i] ^ 0x5c);
    memcpy (outer.data() + 64, h.data(), 32);
    return sha256 (outer.data(), outer.size());
}

inline Key keyFrom (const juce::String& secret)
{
    static constexpr char label[] = "MIDIScoreRecordingSession: entre mis dispositivos, 1";
    return hmac (secret.toRawUTF8(), secret.getNumBytesAsUTF8(), { { label, sizeof (label) - 1 } });
}

/** ChaCha20: lo mismo cifra que descifra. */
inline void chacha20 (const Key& key, const std::array<juce::uint8, 12>& nonce, juce::uint32 counter, juce::uint8* data, size_t size)
{
    auto load = [] (const juce::uint8* p) { return juce::ByteOrder::littleEndianInt (p); };
    auto rot = [] (juce::uint32 v, int n) { return (v << n) | (v >> (32 - n)); };
    juce::uint32 s[16] = { 0x61707865, 0x3320646e, 0x79622d32, 0x6b206574 };
    for (int i = 0; i < 8; ++i) s[4 + i] = load (key.data() + 4 * i);
    s[12] = counter;
    for (int i = 0; i < 3; ++i) s[13 + i] = load (nonce.data() + 4 * i);
    while (size > 0)
    {
        juce::uint32 x[16];
        memcpy (x, s, sizeof (x));
        auto quarter = [&] (int a, int b, int c, int d)
        {
            x[a] += x[b]; x[d] = rot (x[d] ^ x[a], 16);
            x[c] += x[d]; x[b] = rot (x[b] ^ x[c], 12);
            x[a] += x[b]; x[d] = rot (x[d] ^ x[a], 8);
            x[c] += x[d]; x[b] = rot (x[b] ^ x[c], 7);
        };
        for (int i = 0; i < 10; ++i)
        {
            quarter (0, 4, 8, 12); quarter (1, 5, 9, 13); quarter (2, 6, 10, 14); quarter (3, 7, 11, 15);
            quarter (0, 5, 10, 15); quarter (1, 6, 11, 12); quarter (2, 7, 8, 13); quarter (3, 4, 9, 14);
        }
        juce::uint8 stream[64];
        for (int i = 0; i < 16; ++i)
        {
            const auto v = juce::ByteOrder::swapIfBigEndian (x[i] + s[i]);
            memcpy (stream + 4 * i, &v, 4);
        }
        const size_t n = juce::jmin (size, (size_t) 64);
        for (size_t i = 0; i < n; ++i) data[i] ^= stream[i];
        data += n;
        size -= n;
        ++s[12];
    }
}

constexpr char kMagic[4] = { 'M', 'S', 'R', '1' };
constexpr size_t kHead = 4 + 32, kSealSize = 32;

/** «MSR1», 32 bytes al azar (de ellos y la clave salen las de este archivo), lo cifrado y su sello. label: qué es
    (así no se puede dar una cosa por otra). */
inline juce::MemoryBlock close (const Key& master, const juce::String& label, const juce::MemoryBlock& plain)
{
    std::array<juce::uint8, 32> salt;
    std::random_device rd;
    for (size_t i = 0; i < 32; i += 4) { const juce::uint32 v = rd(); memcpy (salt.data() + i, &v, 4); }
    const auto cipher = hmac (master.data(), 32, { { "cifrar", 6 }, { salt.data(), 32 } });
    const auto signer = hmac (master.data(), 32, { { "sellar", 6 }, { salt.data(), 32 } });
    juce::MemoryBlock out (kHead + plain.getSize() + kSealSize);
    auto* p = static_cast<juce::uint8*> (out.getData());
    memcpy (p, kMagic, 4);
    memcpy (p + 4, salt.data(), 32);
    if (plain.getSize() > 0) memcpy (p + kHead, plain.getData(), plain.getSize());
    chacha20 (cipher, {}, 1, p + kHead, plain.getSize());
    const auto mark = hmac (signer.data(), 32, { { label.toRawUTF8(), label.getNumBytesAsUTF8() }, { "\0", 1 }, { p, kHead + plain.getSize() } });
    memcpy (p + kHead + plain.getSize(), mark.data(), kSealSize);
    return out;
}

/** false: no es de esta cuenta (otra clave), o alguien lo ha tocado. */
inline bool open (const Key& master, const juce::String& label, const juce::MemoryBlock& closed, juce::MemoryBlock& plain)
{
    if (closed.getSize() < kHead + kSealSize || memcmp (closed.getData(), kMagic, 4) != 0)
        return false;
    const auto* p = static_cast<const juce::uint8*> (closed.getData());
    const size_t size = closed.getSize() - kHead - kSealSize;
    const auto signer = hmac (master.data(), 32, { { "sellar", 6 }, { p + 4, 32 } });
    const auto mark = hmac (signer.data(), 32, { { label.toRawUTF8(), label.getNumBytesAsUTF8() }, { "\0", 1 }, { p, kHead + size } });
    juce::uint8 different = 0;
    for (size_t i = 0; i < kSealSize; ++i) different |= (juce::uint8) (mark[i] ^ p[kHead + size + i]);
    if (different != 0)
        return false;
    const auto cipher = hmac (master.data(), 32, { { "cifrar", 6 }, { p + 4, 32 } });
    plain.setSize (size);
    if (size > 0) memcpy (plain.getData(), p + kHead, size);
    chacha20 (cipher, {}, 1, static_cast<juce::uint8*> (plain.getData()), size);
    return true;
}
} // namespace ss::seal
