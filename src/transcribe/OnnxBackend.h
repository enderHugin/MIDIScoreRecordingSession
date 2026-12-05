// OnnxBackend.h
#pragma once
#include "Transkun.h"
#include <memory>

namespace ss::transkun
{
/** Abre los tres modelos de la carpeta (transkun-backbone/pairs/heads.onnx).
    Escritorio: ONNX Runtime, cargado al vuelo de runtimeLibrary (onnxruntime.dll / libonnxruntime.so).
    Web: onnxruntime-web, cargado en la página desde baseUrl (no se usan ni la carpeta ni runtimeLibrary). */
std::unique_ptr<Backend> openBackend (const juce::File& modelFolder, const juce::File& runtimeLibrary,
                                      const juce::String& baseUrl, juce::String& error);
} // namespace ss::transkun
