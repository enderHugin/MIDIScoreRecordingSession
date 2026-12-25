# patch_juce.py
"""Prepara una copia de JUCE 8.0.4 para compilar a WebAssembly.

Uso: python3 web/patch_juce.py RUTA_JUCE
Copia los archivos de web/juce/<módulo>/ dentro de los módulos y engancha cada uno donde
JUCE elige el código de cada plataforma. Se puede ejecutar más de una vez.
"""
import pathlib, shutil, sys

here = pathlib.Path(__file__).resolve().parent
juce = pathlib.Path(sys.argv[1]).resolve() / "modules"

# Copiar la capa de navegador
for f in (here / "juce").rglob("*"):
    if f.is_file():
        dst = juce / f.relative_to(here / "juce")
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(f, dst)

def patch(rel, old, new, count=1):
    p = juce / rel
    s = p.read_bytes().decode("utf-8")
    crlf = "\r\n" in s
    s = s.replace("\r\n", "\n")
    if new in s:
        return
    if s.count(old) < count:
        sys.exit(f"patch_juce: no encuentro en {rel}:\n{old}")
    s = s.replace(old, new)
    if crlf:
        s = s.replace("\n", "\r\n")
    p.write_bytes(s.encode("utf-8"))

# Fuentes con FreeType, como en Linux (sin fontconfig)
patch("juce_graphics/juce_graphics.cpp",
      "#elif JUCE_LINUX || JUCE_BSD\n #ifndef JUCE_USE_FREETYPE",
      "#elif JUCE_LINUX || JUCE_BSD || JUCE_WASM\n #ifndef JUCE_USE_FREETYPE")
patch("juce_graphics/juce_graphics.cpp",
      "#elif JUCE_LINUX || JUCE_BSD\n #include \"native/juce_Fonts_linux.cpp\"",
      "#elif JUCE_LINUX || JUCE_BSD || JUCE_WASM\n #include \"native/juce_Fonts_linux.cpp\"")

# Avisos con icono en pantallas estrechas
patch('modules/juce_gui_basics/windows/juce_AlertWindow.cpp',
      '''        attributedText.setJustification (Justification::topLeft);
        textLayout.createLayoutWithBalancedLineLengths (attributedText, (float) w);
        iconSpace = iconWidth;''',
      '''        attributedText.setJustification (Justification::topLeft);
        // (en una pantalla estrecha, el ancho del texto cuenta también el icono: si no, se cortaba por la derecha)
        w = jmin (w, (int) ((float) getParentWidth() * 0.7f) - iconWidth - edgeGap * 4);
        textLayout.createLayoutWithBalancedLineLengths (attributedText, (float) w);
        iconSpace = iconWidth;''')

# Letras que no están en Liberation: de la fuente de signos
patch('modules/juce_graphics/native/juce_Fonts_freetype.cpp',
      '''       #else
        // Font substitution will not work unless fontconfig is enabled.
        jassertfalse;
        return nullptr;
       #endif''',
      '''       #elif JUCE_WASM
        // Lo que no tiene Liberation (el bemol de «Clarinet in B♭», flechas...): de la fuente de signos (web/fonts)
        if (String (ftFace->face->family_name) == "MSRS Signos")
            return {};
        auto signs = FTTypefaceList::getInstance()->createFace ("MSRS Signos", "Regular");
        if (signs == nullptr)
            return {};
        for (const auto character : text)
            if (FT_Get_Char_Index (signs->face, (FT_ULong) character) == 0)
                return {};
        return from (Font (FontOptions ("MSRS Signos", "Regular", 14.0f)));
       #else
        // Font substitution will not work unless fontconfig is enabled.
        jassertfalse;
        return nullptr;
       #endif''')

# juce_core: emscripten_get_now y prioridades de hilos
patch("juce_core/juce_core.cpp",
      " #if JUCE_WASM\n  #include <stdio.h>",
      " #if JUCE_WASM\n  #include <emscripten.h>\n  #include <stdio.h>")
patch("juce_core/native/juce_ThreadPriorities_native.h",
      "       #if JUCE_LINUX || JUCE_BSD\n        { Thread::Priority::highest,    0 },",
      "       #if JUCE_LINUX || JUCE_BSD || JUCE_WASM\n        { Thread::Priority::highest,    0 },")
# Ajustes: en el sistema de archivos persistente del navegador
patch("juce_data_structures/app_properties/juce_PropertiesFile.cpp",
      "   #elif JUCE_LINUX || JUCE_BSD || JUCE_ANDROID\n    auto dir",
      "   #elif JUCE_LINUX || JUCE_BSD || JUCE_ANDROID || JUCE_WASM\n    auto dir")
patch("juce_audio_processors/utilities/juce_PluginHostType.cpp",
      "   #elif JUCE_IOS\n   #elif JUCE_ANDROID\n   #else\n    #error",
      "   #elif JUCE_IOS\n   #elif JUCE_ANDROID\n   #elif JUCE_WASM\n   #else\n    #error")
# Letras hechas por el navegador (más nítidas): JUCE las coloca, el navegador las dibuja
patch("juce_graphics/juce_graphics.h",
      "#include \"native/juce_RenderingHelpers.h\"",
      "#if JUCE_WASM\n #include \"native/juce_BrowserGlyphs_wasm.h\"\n#endif\n#include \"native/juce_RenderingHelpers.h\"")
patch("juce_graphics/juce_graphics.cpp",
      "#include \"fonts/juce_Typeface.cpp\"",
      "#include \"fonts/juce_Typeface.cpp\"\n#if JUCE_WASM\n #include \"native/juce_BrowserGlyphs_wasm.cpp\"\n#endif")
patch("juce_graphics/native/juce_RenderingHelpers.h",
      """    void drawGlyph (uint16_t i, const AffineTransform& t)
    {
        if (stack->clip == nullptr)
            return;
""",
      """    void drawGlyph (uint16_t i, const AffineTransform& t)
    {
        if (stack->clip == nullptr)
            return;
       #if JUCE_WASM
        if (t.isOnlyTranslation() && ! stack->transform.isRotated && drawBrowserGlyph (i, t))
            return;
       #endif
""")
patch("juce_graphics/native/juce_RenderingHelpers.h",
      """protected:
    void drawGlyph (uint16_t i, const AffineTransform& t)""",
      """protected:
   #if JUCE_WASM
    // La letra, hecha por el navegador (ver juce_BrowserGlyphs_wasm.h)
    bool drawBrowserGlyph (uint16_t glyph, const AffineTransform& t)
    {
        const Point<float> pos (t.getTranslationX(), t.getTranslationY());
        auto f = stack->font;
        Point<float> devPos;
        if (stack->transform.isOnlyTranslated)
            devPos = pos + stack->transform.offset.toFloat();
        else
        {
            const auto& m = stack->transform.complexTransform;
            f.setHeight (f.getHeight() * m.mat11);
            const auto xScale = m.mat00 / m.mat11;
            if (std::abs (xScale - 1.0f) > 0.01f)
                f.setHorizontalScale (f.getHorizontalScale() * xScale);
            devPos = stack->transform.transformed (pos);
        }
        // Letra clara u oscura (el navegador las dibuja distinto, como en una página)
        const bool light = stack->fillType.isColour() && stack->fillType.colour.getPerceivedBrightness() > 0.55f;
        const auto* g = BrowserGlyphs::get (f, glyph, devPos.x, light);
        if (g == nullptr)
            return false;
        if (g->image.isNull())
            return true; // en blanco
        const float x = std::floor (devPos.x) + (float) g->offsetX;
        const float y = std::floor (devPos.y) + (float) g->offsetY;
        const auto toUser = stack->transform.getTransform().inverted();
        const auto area = Rectangle<float> (x, y, (float) g->image.getWidth(), (float) g->image.getHeight());
        stack.save();
        stack->clipToImageAlpha (g->image, AffineTransform::translation (x, y).followedBy (toUser));
        if (stack->clip != nullptr)
            stack->fillRect (area.transformedBy (toUser));
        stack.restore();
        return true;
    }
   #endif

    void drawGlyph (uint16_t i, const AffineTransform& t)""")

# Capa de navegador
patch("juce_events/juce_events.cpp",
      "#elif JUCE_ANDROID\n #include \"native/juce_Messaging_android.cpp\"",
      "#elif JUCE_ANDROID\n #include \"native/juce_Messaging_android.cpp\"\n\n#elif JUCE_WASM\n #include \"native/juce_Messaging_wasm.cpp\"")
patch("juce_gui_basics/juce_gui_basics.cpp",
      "#elif JUCE_LINUX || JUCE_BSD\n #include \"native/juce_XSymbols_linux.cpp\"",
      "#elif JUCE_WASM\n #include \"native/juce_Windowing_wasm.cpp\"\n\n#elif JUCE_LINUX || JUCE_BSD\n #include \"native/juce_XSymbols_linux.cpp\"")
patch("juce_events/messages/juce_MessageManager.cpp",
      "#if ! (JUCE_MAC || JUCE_IOS || JUCE_ANDROID)\n// implemented in platform-specific code",
      "#if ! (JUCE_MAC || JUCE_IOS || JUCE_ANDROID || JUCE_WASM)\n// implemented in platform-specific code")
# Audio: Web Audio en el sitio de ALSA; MIDI: Web MIDI
patch("juce_audio_devices/juce_audio_devices.cpp",
      "//==============================================================================\n#elif JUCE_ANDROID\n",
      "//==============================================================================\n#elif JUCE_WASM\n #include <juce_audio_basics/midi/juce_MidiDataConcatenator.h>\n #include \"native/juce_Audio_wasm.cpp\"\n\n//==============================================================================\n#elif JUCE_ANDROID\n")
patch("juce_audio_devices/audio_io/juce_AudioIODeviceType.cpp",
      "#if (JUCE_LINUX || JUCE_BSD) && JUCE_ALSA\n",
      "#if JUCE_WASM\n AudioIODeviceType* juce_createWebAudioIODeviceType();\n AudioIODeviceType* AudioIODeviceType::createAudioIODeviceType_ALSA()         { return juce_createWebAudioIODeviceType(); }\n#elif (JUCE_LINUX || JUCE_BSD) && JUCE_ALSA\n")
# juce_core: archivos e hilos como en Linux (Emscripten tiene POSIX y pthreads)
patch("juce_core/juce_core.cpp",
      "#elif JUCE_WASM\n #include \"native/juce_SystemStats_wasm.cpp\"\n",
      "#elif JUCE_WASM\n #include \"native/juce_SystemStats_wasm.cpp\"\n #include \"native/juce_Core_wasm.cpp\"\n")
patch("juce_graphics/juce_graphics_Harfbuzz.cpp",
      "#if JUCE_LINUX || JUCE_BSD\n #ifndef JUCE_USE_FREETYPE",
      "#if JUCE_LINUX || JUCE_BSD || JUCE_WASM\n #ifndef JUCE_USE_FREETYPE")
patch("juce_audio_utils/juce_audio_utils.cpp",
      "#elif JUCE_LINUX || JUCE_BSD\n #if JUCE_USE_CDREADER\n  #include \"native/juce_AudioCDReader_linux.cpp\"",
      "#elif JUCE_WASM\n #include \"native/juce_BluetoothMidiDevicePairingDialogue_linux.cpp\"\n\n#elif JUCE_LINUX || JUCE_BSD\n #if JUCE_USE_CDREADER\n  #include \"native/juce_AudioCDReader_linux.cpp\"")
patch("juce_graphics/images/juce_Image.cpp",
      "#if JUCE_LINUX || JUCE_BSD\nImagePixelData::Ptr NativeImageType::create",
      "#if JUCE_LINUX || JUCE_BSD || JUCE_WASM\nImagePixelData::Ptr NativeImageType::create")
patch("juce_core/juce_core.cpp",
      "#if ! JUCE_WASM\n #include \"threads/juce_ChildProcess.cpp\"\n #include \"network/juce_WebInputStream.cpp\"\n #include \"streams/juce_URLInputSource.cpp\"\n#endif",
      "#include \"threads/juce_ChildProcess.cpp\"\n#include \"network/juce_WebInputStream.cpp\"\n#include \"streams/juce_URLInputSource.cpp\"")
# Con hilos, emscripten_get_now() cuenta desde 1970 (no cabe en 32 bits): contar desde el arranque
patch("juce_core/native/juce_SystemStats_wasm.cpp",
      "uint32 juce_millisecondsSinceStartup() noexcept\n{\n    return static_cast<uint32> (emscripten_get_now());\n}",
      "uint32 juce_millisecondsSinceStartup() noexcept\n{\n    static const double start = emscripten_get_now();\n    return static_cast<uint32> (emscripten_get_now() - start);\n}")

# La rueda sobre una lista desplegable (ComboBox): una muesca, un elemento (como en el escritorio:
# tools/patch_juce.cmake). En la web cada paso vale 0,4 (x5 = 2: saltaba dos elementos)
patch("juce_gui_basics/widgets/juce_ComboBox.cpp",
      """        mouseWheelAccumulator += wheel.deltaY * 5.0f;

        while (mouseWheelAccumulator > 1.0f)
        {
            mouseWheelAccumulator -= 1.0f;
            nudgeSelectedItem (-1);
        }

        while (mouseWheelAccumulator < -1.0f)
        {
            mouseWheelAccumulator += 1.0f;
            nudgeSelectedItem (1);
        }""",
      """        // MSRS: una muesca de la rueda = un elemento. Antes hacía falta pasar de 1: en Linux (50/256 por
        // muesca, x5 = 0,98) la primera muesca se perdía, y en Windows (120/256) saltaba de dos en dos.
        // Los pasos pequeños (trackpad) se van sumando hasta llegar a uno
        mouseWheelAccumulator += wheel.deltaY * 5.0f;

        if (std::abs (mouseWheelAccumulator) >= 0.9f)
        {
            nudgeSelectedItem (mouseWheelAccumulator > 0.0f ? -1 : 1);
            mouseWheelAccumulator = 0.0f;
        }""")

# La aplicación, viva después de main(): el navegador lleva el bucle (ver runDispatchLoop en juce_Messaging_wasm.cpp)
patch ("juce_events/messages/juce_ApplicationBase.cpp",
       """int JUCEApplicationBase::main()
{
    ScopedJuceInitialiser_GUI libraryInitialiser;""",
       """int JUCEApplicationBase::main()
{
   #if JUCE_WASM
    new ScopedJuceInitialiser_GUI();
    auto* const webApp = createInstance();
    if (webApp->initialiseApp())
        MessageManager::getInstance()->runDispatchLoop();
    return 0;
   #endif
    ScopedJuceInitialiser_GUI libraryInitialiser;""")
