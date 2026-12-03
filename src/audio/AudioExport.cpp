// AudioExport.cpp
extern "C"
{
#include <layer3.h>
}
#include "AudioExport.h"
#include <vector>

namespace ss
{
struct AudioFileSink::Mp3
{
    shine_t encoder = nullptr;
    std::unique_ptr<juce::FileOutputStream> out;
    int perPass = 1152;
    std::vector<int16_t> left, right; // muestras pendientes (menos de perPass)
    juce::Random random;

    ~Mp3()
    {
        if (encoder != nullptr)
            shine_close (encoder);
    }

    int16_t toPcm (float v)
    {
        // Ruido de redondeo triangular, de un bit: evita la distorsión en los finales suaves
        const float dither = (random.nextFloat() - random.nextFloat());
        const float s = v * 32767.0f + dither;
        return (int16_t) juce::jlimit (-32768, 32767, (int) std::lround (s));
    }

    bool encodePass()
    {
        int16_t* channels[2] = { left.data(), right.data() };
        int written = 0;
        auto* data = shine_encode_buffer (encoder, channels, &written);
        if (written > 0 && ! out->write (data, (size_t) written))
            return false;
        return true;
    }
};

AudioFileSink::AudioFileSink() = default;
AudioFileSink::~AudioFileSink() { close(); }

bool AudioFileSink::mp3SampleRateOk (double sampleRate)
{
    const int sr = juce::roundToInt (sampleRate);
    return sr == 32000 || sr == 44100 || sr == 48000;
}

bool AudioFileSink::open (const juce::File& file, Format f, double sampleRate, int mp3Kbps, juce::String& error)
{
    close();
    format = f;
    clipped = 0;
    file.deleteFile();

    if (f == Format::mp3)
    {
        if (! mp3SampleRateOk (sampleRate))
        {
            error = "El MP3 necesita 32000, 44100 o 48000 Hz.";
            return false;
        }
        shine_config_t config;
        shine_set_config_mpeg_defaults (&config.mpeg);
        config.wave.channels = PCM_STEREO;
        config.wave.samplerate = juce::roundToInt (sampleRate);
        config.mpeg.mode = STEREO;
        config.mpeg.bitr = mp3Kbps;
        if (shine_check_config (config.wave.samplerate, config.mpeg.bitr) < 0)
        {
            error = juce::String::fromUTF8 ("Velocidad MP3 no válida: ") + juce::String (mp3Kbps) + " kbps.";
            return false;
        }
        auto m = std::make_unique<Mp3>();
        m->encoder = shine_initialise (&config);
        if (m->encoder == nullptr)
        {
            error = "No se pudo preparar el codificador MP3.";
            return false;
        }
        m->perPass = shine_samples_per_pass (m->encoder);
        m->out = std::make_unique<juce::FileOutputStream> (file);
        if (m->out->failedToOpen())
        {
            error = "No se pudo crear " + file.getFullPathName();
            return false;
        }
        m->left.reserve ((size_t) m->perPass);
        m->right.reserve ((size_t) m->perPass);
        mp3 = std::move (m);
        return true;
    }

    auto stream = std::make_unique<juce::FileOutputStream> (file);
    if (stream->failedToOpen())
    {
        error = "No se pudo crear " + file.getFullPathName();
        return false;
    }
    juce::WavAudioFormat wav;
    const int bits = f == Format::wavFloat ? 32 : f == Format::wav24 ? 24 : 16;
    std::unique_ptr<juce::OutputStream> os (stream.release());
    wavWriter.reset (wav.createWriterFor (os.get(), sampleRate, 2, bits, {}, 0));
    if (wavWriter == nullptr)
    {
        error = "No se pudo escribir el WAV.";
        return false;
    }
    os.release(); // ahora es del escritor
    return true;
}

bool AudioFileSink::write (const float* left, const float* right, int numSamples)
{
    if (numSamples > tmpSize)
    {
        tmpL.realloc ((size_t) numSamples);
        tmpR.realloc ((size_t) numSamples);
        tmpSize = numSamples;
    }
    if (format == Format::wavFloat && wavWriter != nullptr)
    {
        const float* chans[2] = { left, right };
        return wavWriter->writeFromFloatArrays (chans, 2, numSamples);
    }
    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i], r = right[i];
        if (std::abs (l) > 1.0f) { l = juce::jlimit (-1.0f, 1.0f, l); ++clipped; }
        if (std::abs (r) > 1.0f) { r = juce::jlimit (-1.0f, 1.0f, r); ++clipped; }
        tmpL[i] = l;
        tmpR[i] = r;
    }

    if (wavWriter != nullptr)
    {
        const float* chans[2] = { tmpL.get(), tmpR.get() };
        return wavWriter->writeFromFloatArrays (chans, 2, numSamples);
    }

    if (mp3 != nullptr)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            mp3->left.push_back (mp3->toPcm (tmpL[i]));
            mp3->right.push_back (mp3->toPcm (tmpR[i]));
            if ((int) mp3->left.size() == mp3->perPass)
            {
                if (! mp3->encodePass())
                    return false;
                mp3->left.clear();
                mp3->right.clear();
            }
        }
        return true;
    }
    return false;
}

bool AudioFileSink::close()
{
    bool ok = true;
    if (wavWriter != nullptr)
    {
        ok = wavWriter->flush();
        wavWriter.reset();
    }
    if (mp3 != nullptr)
    {
        if (! mp3->left.empty())
        {
            mp3->left.resize ((size_t) mp3->perPass, 0);
            mp3->right.resize ((size_t) mp3->perPass, 0);
            ok = mp3->encodePass() && ok;
        }
        int written = 0;
        auto* data = shine_flush (mp3->encoder, &written);
        if (written > 0)
            ok = mp3->out->write (data, (size_t) written) && ok;
        mp3->out->flush();
        ok = mp3->out->getStatus().wasOk() && ok;
        mp3.reset();
    }
    return ok;
}
} // namespace ss
