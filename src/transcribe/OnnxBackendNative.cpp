// OnnxBackendNative.cpp
#include "OnnxBackend.h"

#if ! JUCE_WASM
#include "../../third_party/onnxruntime/onnxruntime_c_api.h"
#include <array>
#include <thread>

namespace ss::transkun
{
namespace
{
/** ONNX Runtime por su interfaz en C, cargado como biblioteca dinámica (no hace falta enlazarlo ni
    llevarlo en el instalador: se descarga con el modelo). */
class NativeBackend : public Backend
{
public:
    ~NativeBackend() override
    {
        if (api == nullptr)
            return;
        for (auto* s : sessions)
            if (s != nullptr) api->ReleaseSession (s);
        if (memInfo != nullptr) api->ReleaseMemoryInfo (memInfo);
        if (env != nullptr) api->ReleaseEnv (env);
    }

    bool open (const juce::File& folder, const juce::File& libFile, juce::String& error)
    {
        if (! lib.open (libFile.getFullPathName()))
        {
            error = juce::String::fromUTF8 ("No se pudo cargar ONNX Runtime: ") + libFile.getFullPathName();
            return false;
        }
        using GetApiBase = const OrtApiBase* (ORT_API_CALL*) ();
        auto getBase = (GetApiBase) lib.getFunction ("OrtGetApiBase");
        if (getBase == nullptr || (api = getBase()->GetApi (ORT_API_VERSION)) == nullptr)
        {
            error = juce::String::fromUTF8 ("La versión de ONNX Runtime no sirve");
            return false;
        }
        if (! check (api->CreateEnv (ORT_LOGGING_LEVEL_WARNING, "transkun", &env), error)
            || ! check (api->CreateCpuMemoryInfo (OrtArenaAllocator, OrtMemTypeDefault, &memInfo), error))
            return false;
        OrtSessionOptions* opts = nullptr;
        if (! check (api->CreateSessionOptions (&opts), error))
            return false;
        api->SetIntraOpNumThreads (opts, (int) juce::jlimit (1u, 8u, std::thread::hardware_concurrency()));
        api->SetSessionGraphOptimizationLevel (opts, ORT_ENABLE_ALL);
        const char* names[] = { "transkun-backbone.onnx", "transkun-pairs.onnx", "transkun-heads.onnx" };
        bool ok = true;
        for (int i = 0; i < 3 && ok; ++i)
        {
            const auto path = folder.getChildFile (names[i]).getFullPathName();
           #if JUCE_WINDOWS
            ok = check (api->CreateSession (env, path.toWideCharPointer(), opts, &sessions[(size_t) i]), error);
           #else
            ok = check (api->CreateSession (env, path.toRawUTF8(), opts, &sessions[(size_t) i]), error);
           #endif
        }
        api->ReleaseSessionOptions (opts);
        return ok;
    }

    bool run (int model, const float* input, const std::vector<int64_t>& shape,
              std::vector<std::vector<float>>& outs, juce::String& error) override
    {
        static const char* inNames[] = { "features", "ctx", "attr" };
        static const std::vector<const char*> outNames[] = { { "ctx" }, { "S" }, { "vel", "of" } };
        size_t count = 1;
        for (auto d : shape)
            count *= (size_t) d;
        OrtValue* in = nullptr;
        if (! check (api->CreateTensorWithDataAsOrtValue (memInfo, const_cast<float*> (input), count * sizeof (float),
                                                          shape.data(), shape.size(),
                                                          ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in), error))
            return false;
        const auto& on = outNames[model];
        std::vector<OrtValue*> results (on.size(), nullptr);
        const char* inName = inNames[model];
        const bool ok = check (api->Run (sessions[(size_t) model], nullptr, &inName, (const OrtValue* const*) &in, 1,
                                         on.data(), on.size(), results.data()), error);
        api->ReleaseValue (in);
        outs.resize (on.size());
        for (size_t i = 0; i < results.size(); ++i)
        {
            if (ok && results[i] != nullptr)
            {
                OrtTensorTypeAndShapeInfo* sh = nullptr;
                size_t n = 0;
                float* data = nullptr;
                api->GetTensorTypeAndShape (results[i], &sh);
                api->GetTensorShapeElementCount (sh, &n);
                api->ReleaseTensorTypeAndShapeInfo (sh);
                api->GetTensorMutableData (results[i], (void**) &data);
                outs[i].assign (data, data + n);
            }
            if (results[i] != nullptr)
                api->ReleaseValue (results[i]);
        }
        return ok;
    }

private:
    juce::DynamicLibrary lib;
    const OrtApi* api = nullptr;
    OrtEnv* env = nullptr;
    OrtMemoryInfo* memInfo = nullptr;
    std::array<OrtSession*, 3> sessions {};

    bool check (OrtStatus* status, juce::String& error)
    {
        if (status == nullptr)
            return true;
        error = juce::String ("ONNX Runtime: ") + api->GetErrorMessage (status);
        api->ReleaseStatus (status);
        return false;
    }
};
} // namespace

std::unique_ptr<Backend> openBackend (const juce::File& modelFolder, const juce::File& runtimeLibrary,
                                      const juce::String&, juce::String& error)
{
    auto b = std::make_unique<NativeBackend>();
    if (! b->open (modelFolder, runtimeLibrary, error))
        return nullptr;
    return b;
}
} // namespace ss::transkun
#endif
