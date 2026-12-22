// FastBase64.h
#pragma once
#include <juce_core/juce_core.h>
#include <array>

namespace ss::base64
{
/** Lo mismo que MemoryBlock::toBase64Encoding / fromBase64Encoding (idénticos, byte a byte: «N.» y 6 bits por
    carácter, del bit más bajo al más alto), pero de tres en tres bytes en vez de bit a bit. Con el sonido grabado de
    una obra o la foto de un tema (varios MB), los de JUCE dejaban el programa parado un buen rato en un iPad. */
inline juce::String encode (const juce::MemoryBlock& block)
{
    static constexpr char table[] = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+";
    const auto* d = static_cast<const juce::uint8*> (block.getData());
    const size_t size = block.getSize(), numChars = ((size << 3) + 5) / 6;
    const auto head = juce::String ((unsigned int) size) + ".";
    juce::String out;
    out.preallocateBytes ((size_t) head.length() + numChars + 8);
    auto* p = const_cast<char*> (out.toRawUTF8());
    memcpy (p, head.toRawUTF8(), (size_t) head.length());
    p += head.length();
    size_t i = 0, left = numChars;
    for (; i + 3 <= size; i += 3, left -= 4)
    {
        const juce::uint32 v = (juce::uint32) d[i] | ((juce::uint32) d[i + 1] << 8) | ((juce::uint32) d[i + 2] << 16);
        *p++ = table[v & 63]; *p++ = table[(v >> 6) & 63]; *p++ = table[(v >> 12) & 63]; *p++ = table[(v >> 18) & 63];
    }
    juce::uint32 v = 0;
    for (size_t k = 0; i + k < size; ++k)
        v |= (juce::uint32) d[i + k] << (8 * k);
    for (; left > 0; --left, v >>= 6)
        *p++ = table[v & 63];
    *p = 0;
    return out;
}

inline bool decode (const char* s, size_t length, juce::MemoryBlock& block)
{
    static const auto table = []
    {
        std::array<signed char, 256> t {};
        t.fill (-1);
        for (int c = 43; c <= 122; ++c) t[(size_t) c] = 0; // (los que no son de la tabla, en medio, cuentan como 0: igual que JUCE)
        const char* order = ".ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+";
        for (int i = 0; i < 64; ++i) t[(size_t) (juce::uint8) order[i]] = (signed char) i;
        return t;
    }();
    const auto* end = s + length;
    const auto* dot = static_cast<const char*> (memchr (s, '.', length));
    if (dot == nullptr)
        return false;
    const auto needed = juce::String (s, (size_t) (dot - s)).getLargeIntValue();
    if (needed < 0 || (size_t) needed > length) // (cada byte ocupa más de un carácter)
        return false;
    block.setSize ((size_t) needed, false);
    auto* out = static_cast<juce::uint8*> (block.getData());
    auto* const last = out + needed;
    juce::uint32 bits = 0;
    int have = 0;
    for (const auto* c = dot + 1; c < end && out < last; ++c)
    {
        const int v = table[(size_t) (juce::uint8) *c];
        if (v < 0)
            continue;
        bits |= (juce::uint32) v << have;
        have += 6;
        if (have >= 8)
        {
            *out++ = (juce::uint8) bits;
            bits >>= 8;
            have -= 8;
        }
    }
    if (out < last)
    {
        *out++ = (juce::uint8) bits;
        memset (out, 0, (size_t) (last - out));
    }
    return true;
}

inline bool decode (const juce::String& s, juce::MemoryBlock& block) { return decode (s.toRawUTF8(), s.getNumBytesAsUTF8(), block); }

/** El base64 de siempre (RFC 4648: el de GitHub), al final de out. */
inline void appendStandard (juce::MemoryBlock& out, const void* data, size_t size)
{
    static constexpr char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    const auto at = out.getSize();
    out.setSize (at + (size + 2) / 3 * 4, false);
    auto* p = static_cast<char*> (out.getData()) + at;
    const auto* d = static_cast<const juce::uint8*> (data);
    size_t i = 0;
    for (; i + 3 <= size; i += 3)
    {
        const juce::uint32 v = ((juce::uint32) d[i] << 16) | ((juce::uint32) d[i + 1] << 8) | (juce::uint32) d[i + 2];
        *p++ = table[v >> 18]; *p++ = table[(v >> 12) & 63]; *p++ = table[(v >> 6) & 63]; *p++ = table[v & 63];
    }
    if (i < size)
    {
        const juce::uint32 v = ((juce::uint32) d[i] << 16) | (i + 1 < size ? (juce::uint32) d[i + 1] << 8 : 0u);
        *p++ = table[v >> 18]; *p++ = table[(v >> 12) & 63];
        *p++ = i + 1 < size ? table[(v >> 6) & 63] : '=';
        *p++ = '=';
    }
}
} // namespace ss::base64
