// Theme.cpp
#include "Theme.h"
#include "../util/FastBase64.h"

namespace ss
{
namespace
{
juce::String modeId (int m)
{
    static const char* ids[] = { "rellenar", "ajustar", "mosaico", "centrada" };
    return ids[juce::jlimit (0, 3, m)];
}

int modeFromId (const juce::String& s)
{
    for (int m = 0; m < 4; ++m)
        if (modeId (m) == s)
            return m;
    return Theme::Fill;
}
} // namespace

//==============================================================================
std::array<ZoneTint, kNumThemeZones> Theme::defaultZones()
{
    std::array<ZoneTint, kNumThemeZones> z {};
    auto& glow = z[(size_t) ThemeZone::LockGlow]; // ámbar
    glow.hue = 42.0f;
    glow.sat = 1.0f;
    return z;
}

style::LockGlow Theme::lockGlow() const
{
    const auto& z = zone (ThemeZone::LockGlow);
    const auto pure = juce::Colour::fromHSV (z.hue / 360.0f, z.sat, 1.0f, 1.0f);
    style::LockGlow l;
    l.colour = z.bri >= 0.0f ? pure.interpolatedWith (juce::Colours::white, z.bri) : pure.withMultipliedBrightness (1.0f + z.bri);
    l.opacity = lockGlowOpacity;
    l.contrast = z.con;
    return l;
}

void Theme::setLockGlowColour (juce::Colour c)
{
    auto& z = zone (ThemeZone::LockGlow);
    if (c.getSaturation() > 0.0f) z.hue = c.getHue() * 360.0f;
    z.sat = c.getSaturation();
    z.bri = c.getBrightness() - 1.0f;
}

const char* Theme::zoneName (ThemeZone z)
{
    switch (z)
    {
        case ThemeZone::Palettes: return "Paletas";
        case ThemeZone::Mixer:    return "Mezclador";
        case ThemeZone::Menu:     return "Men\xc3\xba";
        case ThemeZone::Toolbar:  return "Botones superiores";
        case ThemeZone::Ruler:    return "Regla";
        case ThemeZone::Windows:  return "Ventanas";
        case ThemeZone::Fields:   return "Campos y listas";
        case ThemeZone::MarksEffect: return "Din\xc3\xa1micas con efecto";
        case ThemeZone::MarksShown:  return "Din\xc3\xa1micas solo le\xc3\xad" "das";
        case ThemeZone::LockGlow:    return "Brillo del candado";
        case ThemeZone::count:    break;
    }
    return "";
}

const char* Theme::zoneId (ThemeZone z)
{
    switch (z)
    {
        case ThemeZone::Palettes: return "paletas";
        case ThemeZone::Mixer:    return "mezclador";
        case ThemeZone::Menu:     return "menu";
        case ThemeZone::Toolbar:  return "barra";
        case ThemeZone::Ruler:    return "regla";
        case ThemeZone::Windows:  return "ventanas";
        case ThemeZone::Fields:   return "campos";
        case ThemeZone::MarksEffect: return "dinamicasEfecto";
        case ThemeZone::MarksShown:  return "dinamicasLeidas";
        case ThemeZone::LockGlow:    return "candado";
        case ThemeZone::count:    break;
    }
    return "";
}

juce::var Theme::toVar (bool embedImage, const juce::File& imagesDir) const
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("tipo", "tema-midi-score-recording-session");
    root->setProperty ("version", 1);
    root->setProperty ("nombre", name);
    if (originOwner.isNotEmpty())
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("usuario", originOwner);
        o->setProperty ("ruta", originPath);
        o->setProperty ("sha", originSha);
        if (skippedSha.isNotEmpty()) o->setProperty ("descartada", skippedSha);
        root->setProperty ("origen", juce::var (o));
    }
    auto* zonesObj = new juce::DynamicObject();
    for (int i = 0; i < kNumThemeZones; ++i)
    {
        const auto& z = zones[(size_t) i];
        auto* o = new juce::DynamicObject();
        o->setProperty ("tono", juce::roundToInt (z.hue));
        o->setProperty ("saturacion", juce::roundToInt (z.sat * 100.0f));
        o->setProperty ("brillo", juce::roundToInt (z.bri * 100.0f));
        o->setProperty ("contraste", juce::roundToInt (z.con * 100.0f));
        if (i == (int) ThemeZone::LockGlow)
            o->setProperty ("opacidad", juce::roundToInt (lockGlowOpacity * 100.0f));
        else if (i >= (int) ThemeZone::MarksEffect)
            o->setProperty ("grosor", juce::roundToInt (markWeight[(size_t) (i - (int) ThemeZone::MarksEffect)] * 100.0f));
        zonesObj->setProperty (zoneId ((ThemeZone) i), juce::var (o));
    }
    root->setProperty ("zonas", juce::var (zonesObj));
    // "enlazadas": el primer grupo (lo que entienden las versiones anteriores); "grupos": todos
    juce::Array<juce::var> links;
    auto* groups = new juce::DynamicObject();
    for (int i = 0; i < kNumThemeZones; ++i)
    {
        if (link[(size_t) i] == 1)
            links.add (zoneId ((ThemeZone) i));
        if (link[(size_t) i] != 0)
            groups->setProperty (zoneId ((ThemeZone) i), link[(size_t) i]);
    }
    root->setProperty ("enlazadas", links);
    root->setProperty ("grupos", juce::var (groups));
    auto* form = new juce::DynamicObject();
    form->setProperty ("relieve", relief);
    form->setProperty ("contadorTono", juce::roundToInt (ledHue));
    form->setProperty ("contadorInvertido", ledInvert);
    form->setProperty ("redondeo", juce::roundToInt (shape.roundness * 100.0f));
    form->setProperty ("brillo", juce::roundToInt (shape.gloss * 100.0f));
    form->setProperty ("dureza", juce::roundToInt (shape.hardness * 100.0f));
    form->setProperty ("sombra", juce::roundToInt (shape.shadow * 100.0f));
    form->setProperty ("volumen", juce::roundToInt (shape.depth * 100.0f));
    form->setProperty ("tipoVolumen", shape.volumeStyle);
    // (los brillos nuevos, aparte: una versión anterior del programa que abra el tema pone el más parecido de los suyos)
    static const int olderGloss[] = { 0, 1, 2, 3, 4, 0, 0, 0, 1 };
    form->setProperty ("tipoBrillo", olderGloss[juce::jlimit (0, style::Shape::numGlossStyles - 1, shape.glossStyle)]);
    form->setProperty ("tipoBrillo2", shape.glossStyle);
    form->setProperty ("tipoBorde", shape.edgeStyle);
    form->setProperty ("colorBrillo", "#" + shape.glossColour.toDisplayString (false));
    form->setProperty ("colorBorde", "#" + shape.edgeColour.toDisplayString (false));
    form->setProperty ("puntoTamano", juce::roundToInt (shape.spotSize * 100.0f));
    form->setProperty ("puntoAnclaje", shape.spotAnchor);
    form->setProperty ("puntoH", juce::roundToInt (shape.spotX * 100.0f));
    form->setProperty ("puntoV", juce::roundToInt (shape.spotY * 100.0f));
    form->setProperty ("bordeGrosor", juce::roundToInt (shape.bevelWidth * 100.0f));
    form->setProperty ("bordeOpacidad", juce::roundToInt (shape.bevelOpacity * 100.0f));
    form->setProperty ("bordeDegradado", juce::roundToInt (shape.bevelFade * 100.0f));
    {
        form->setProperty ("textura", style::textureId (shape.texture));
        form->setProperty ("texturaCantidad", juce::roundToInt (shape.textureAmount * 100.0f));
        form->setProperty ("texturaInvertida", shape.textureInvert);
        form->setProperty ("texturaZoom", juce::roundToInt (shape.textureScale * 100.0f));
        auto* gr = new juce::DynamicObject();
        gr->setProperty ("desde", "#" + shape.textureFrom.toDisplayString (false));
        gr->setProperty ("hasta", "#" + shape.textureTo.toDisplayString (false));
        gr->setProperty ("direccion", shape.textureGradient);
        form->setProperty ("texturaDegradado", juce::var (gr));
    }
    root->setProperty ("forma", juce::var (form));
    auto* ic = new juce::DynamicObject();
    static const char* sets[] = { "clasicos", "lineas", "redondos", "rellenos", "gruesos", "planos", "pixel" };
    ic->setProperty ("estilo", sets[juce::jlimit (0, (int) style::Icons::numSets - 1, icons.set)]);
    ic->setProperty ("color", "#" + icons.colour.toDisplayString (false));
    ic->setProperty ("texto", icons.labels);
    root->setProperty ("iconos", juce::var (ic));
    {
        auto lookVar = [] (const style::TrackLook& l)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("saturacion", juce::roundToInt (l.sat * 100.0f));
            o->setProperty ("brillo", juce::roundToInt (l.bri * 100.0f));
            o->setProperty ("contraste", juce::roundToInt (l.con * 100.0f));
            if (l.keepBri) o->setProperty ("brilloDelTema", true);
            if (l.keepCon) o->setProperty ("contrasteDelTema", true);
            return juce::var (o);
        };
        auto* tracks = new juce::DynamicObject();
        tracks->setProperty ("mezclador", lookVar (trackMixer));
        tracks->setProperty ("partitura", lookVar (trackScore));
        root->setProperty ("pistasConColor", juce::var (tracks));
    }
    root->setProperty ("fondoVentana", "#" + window.toDisplayString (false));
    root->setProperty ("papel", "#" + paper.toDisplayString (false));
    // Las texturas propias: «texturaPapel...», «texturaFondo...» (la ventana) y «texturaMenu...»
    for (int s = 0; s < numSurfaces; ++s)
    {
        const auto& l = surfaces[(size_t) s];
        const juce::String key = surfaceKey (s);
        if (s != PaperSurface && l.kind == 0)
            continue; // (sin textura: como los temas de antes)
        root->setProperty (key, style::textureId (l.kind));
        root->setProperty (key + "Cantidad", juce::roundToInt (l.amount * 100.0f));
        root->setProperty (key + "Invertida", l.invert);
        root->setProperty (key + "Zoom", juce::roundToInt (l.scale * 100.0f));
        auto* gr = new juce::DynamicObject();
        gr->setProperty ("desde", "#" + l.from.toDisplayString (false));
        gr->setProperty ("hasta", "#" + l.to.toDisplayString (false));
        gr->setProperty ("direccion", l.gradient);
        root->setProperty (key + "Degradado", juce::var (gr));
    }
    {
        auto* acc = new juce::DynamicObject();
        acc->setProperty ("seleccion", "#" + selection.toDisplayString (false));
        acc->setProperty ("activo", "#" + active.toDisplayString (false));
        acc->setProperty ("candado", "#" + lockGlow().colour.toDisplayString (false));
        root->setProperty ("acentos", juce::var (acc));
    }
    {
        auto* score = new juce::DynamicObject();
        score->setProperty ("pentagrama", "#" + staff.toDisplayString (false));
        score->setProperty ("notas", "#" + notes.toDisplayString (false));
        score->setProperty ("seleccionado", "#" + selected.toDisplayString (false));
        score->setProperty ("bajoElRaton", "#" + hover.toDisplayString (false));
        score->setProperty ("suena", "#" + sounding.toDisplayString (false));
        score->setProperty ("reproduccion", "#" + playhead.toDisplayString (false));
        score->setProperty ("texto", "#" + text.toDisplayString (false));
        root->setProperty ("partitura", juce::var (score));
    }
    if (textureFile.isNotEmpty())
    {
        // La imagen de la textura propia (en el tema exportado, dentro)
        auto* tex = new juce::DynamicObject();
        tex->setProperty ("archivo", textureFile);
        if (embedImage)
        {
            juce::MemoryBlock data;
            if (imagesDir.getChildFile (textureFile).loadFileAsData (data))
                tex->setProperty ("datos", base64::encode (data));
        }
        root->setProperty ("texturaImagen", juce::var (tex));
    }
    if (imageFile.isNotEmpty())
    {
        auto* img = new juce::DynamicObject();
        img->setProperty ("archivo", imageFile);
        img->setProperty ("opacidad", juce::roundToInt (imageOpacity * 100.0f));
        img->setProperty ("modo", modeId (imageMode));
        img->setProperty ("horizontal", imageAlignX);
        img->setProperty ("vertical", imageAlignY);
        if (embedImage)
        {
            juce::MemoryBlock data;
            if (imagesDir.getChildFile (imageFile).loadFileAsData (data))
                img->setProperty ("datos", base64::encode (data));
        }
        root->setProperty ("imagen", juce::var (img));
    }
    if (layout.isObject())
        root->setProperty ("disposicion", layout);
    return juce::var (root);
}

const char* Theme::surfaceKey (int s)
{
    return s == WindowSurface ? "texturaFondo" : s == MenuSurface ? "texturaMenu" : "texturaPapel";
}

namespace
{
/** El degradado de una textura: {"desde": "#RRGGBB", "hasta": "#RRGGBB", "direccion": 0..4} (sin él, blanco y blanco). */
void readTextureGradient (const juce::var& o, juce::Colour& from, juce::Colour& to, int& direction)
{
    if (! o.isObject())
        return;
    auto c = [&o] (const char* key, juce::Colour fallback)
    {
        const auto s = o.getProperty (key, {}).toString().trimCharactersAtStart ("#");
        return s.length() == 6 ? juce::Colour::fromString ("ff" + s) : fallback;
    };
    from = c ("desde", from);
    to = c ("hasta", to);
    direction = juce::jlimit (0, 4, (int) o.getProperty ("direccion", 0));
}
} // namespace

Theme Theme::fromVar (const juce::var& v, const juce::File& imagesDir)
{
    Theme t;
    t.name = v.getProperty ("nombre", t.name).toString();
    if (const auto o = v["origen"]; o.isObject())
    {
        t.originOwner = o.getProperty ("usuario", {}).toString();
        t.originPath = o.getProperty ("ruta", {}).toString();
        t.originSha = o.getProperty ("sha", {}).toString();
        t.skippedSha = o.getProperty ("descartada", {}).toString();
    }
    if (v["disposicion"].isObject())
        t.layout = v["disposicion"];
    if (auto* zonesObj = v["zonas"].getDynamicObject())
        for (int i = 0; i < kNumThemeZones; ++i)
        {
            const auto z = zonesObj->getProperty (zoneId ((ThemeZone) i));
            if (i == (int) ThemeZone::LockGlow)
            {
                if (! z.isObject()) continue; // un tema de antes: su color, de los acentos (abajo)
                t.lockGlowOpacity = juce::jlimit (0.05f, 1.0f, (float) (double) z.getProperty ("opacidad", 35) / 100.0f);
            }
            auto& out = t.zones[(size_t) i];
            out.hue = juce::jlimit (0.0f, 360.0f, (float) (double) z.getProperty ("tono", 0));
            out.sat = juce::jlimit (0.0f, 1.0f, (float) (double) z.getProperty ("saturacion", 0) / 100.0f);
            out.bri = juce::jlimit (-1.0f, 1.0f, (float) (double) z.getProperty ("brillo", 0) / 100.0f);
            out.con = juce::jlimit (-1.0f, 1.0f, (float) (double) z.getProperty ("contraste", 0) / 100.0f);
            if (i >= (int) ThemeZone::MarksEffect && i != (int) ThemeZone::LockGlow)
                t.markWeight[(size_t) (i - (int) ThemeZone::MarksEffect)] = juce::jlimit (0.5f, 4.0f, (float) (double) z.getProperty ("grosor", 100) / 100.0f);
        }
    if (auto* groups = v["grupos"].getDynamicObject())
    {
        for (int i = 0; i < kNumThemeZones; ++i)
            t.link[(size_t) i] = juce::jlimit (0, kNumLinkGroups, (int) groups->getProperty (zoneId ((ThemeZone) i)));
    }
    else if (auto* links = v["enlazadas"].getArray())
        for (int i = 0; i < kNumThemeZones; ++i)
            t.link[(size_t) i] = links->contains (juce::var (zoneId ((ThemeZone) i))) ? 1 : 0;
    // Los temas de antes no tenían «Ventanas»: eran del color de las paletas (y con ellas, enlazadas)
    if (auto* zonesObj = v["zonas"].getDynamicObject(); zonesObj == nullptr || ! zonesObj->hasProperty (zoneId (ThemeZone::Windows)))
    {
        t.zones[(size_t) ThemeZone::Windows] = t.zones[(size_t) ThemeZone::Palettes];
        t.link[(size_t) ThemeZone::Windows] = t.link[(size_t) ThemeZone::Palettes];
    }
    auto colour = [&v] (const char* key, juce::Colour fallback)
    {
        const auto s = v.getProperty (key, {}).toString().trimCharactersAtStart ("#");
        return s.length() == 6 ? juce::Colour::fromString ("ff" + s) : fallback;
    };
    if (const auto form = v["forma"]; form.isObject())
    {
        auto pct = [&form] (const char* key, float def, float lo, float hi)
        {
            return juce::jlimit (lo, hi, (float) (double) form.getProperty (key, def * 100.0f) / 100.0f);
        };
        t.relief = (bool) form.getProperty ("relieve", true);
        t.ledHue = juce::jlimit (0.0f, 360.0f, (float) (double) form.getProperty ("contadorTono", 134.0));
        t.ledInvert = (bool) form.getProperty ("contadorInvertido", false);
        t.shape.roundness = pct ("redondeo", 1.0f, 0.0f, 3.0f);
        t.shape.gloss = pct ("brillo", 0.5f, 0.0f, 1.0f);
        t.shape.hardness = pct ("dureza", 0.0f, 0.0f, 1.0f);
        t.shape.shadow = pct ("sombra", 1.0f, 0.0f, 2.0f);
        t.shape.depth = pct ("volumen", 1.0f, 0.0f, 2.0f);
        t.shape.volumeStyle = juce::jlimit (0, 3, (int) form.getProperty ("tipoVolumen", 0));
        t.shape.glossStyle = form.hasProperty ("tipoBrillo2") ? juce::jlimit (0, style::Shape::numGlossStyles - 1, (int) form.getProperty ("tipoBrillo2", 0))
                                                              : juce::jlimit (0, 4, (int) form.getProperty ("tipoBrillo", 0));
        t.shape.edgeStyle = juce::jlimit (0, style::Shape::numEdgeStyles - 1, (int) form.getProperty ("tipoBorde", 0));
        // El color del brillo y el del contorno (los temas de antes: blanco y negro, como eran)
        auto formColour = [&form] (const char* key, juce::Colour fallback)
        {
            const auto s = form.getProperty (key, {}).toString().trimCharactersAtStart ("#");
            return s.length() == 6 ? juce::Colour::fromString ("ff" + s) : fallback;
        };
        t.shape.glossColour = formColour ("colorBrillo", juce::Colour (0xffffffff));
        t.shape.edgeColour = formColour ("colorBorde", juce::Colour (0xff000000));
        t.shape.spotSize = pct ("puntoTamano", 1.0f, 0.2f, 3.0f);
        t.shape.spotAnchor = juce::jlimit (0, 8, (int) form.getProperty ("puntoAnclaje", 0));
        t.shape.spotX = pct ("puntoH", 0.0f, -1.0f, 1.0f);
        t.shape.spotY = pct ("puntoV", 0.0f, -1.0f, 1.0f);
        // Las líneas del bisel: los temas de antes las sacaban del volumen (grosor y fuerza)
        t.shape.bevelWidth = pct ("bordeGrosor", juce::jlimit (1.0f, 3.0f, 1.5f * t.shape.depth), 0.5f, 6.0f);
        t.shape.bevelOpacity = pct ("bordeOpacidad", juce::jlimit (0.0f, 1.0f, 0.55f * t.shape.depth), 0.0f, 1.0f);
        t.shape.bevelFade = pct ("bordeDegradado", 0.0f, 0.0f, 1.0f);
        const auto tex = form.getProperty ("textura", "ninguna").toString();
        t.shape.texture = 0;
        for (int i = 0; i < style::Shape::numTextures; ++i)
            if (tex == style::textureId (i)) t.shape.texture = i;
        t.shape.textureAmount = pct ("texturaCantidad", 0.5f, 0.0f, 1.0f);
        t.shape.textureInvert = (bool) form.getProperty ("texturaInvertida", false);
        t.shape.textureScale = pct ("texturaZoom", 1.0f, 0.25f, 4.0f);
        readTextureGradient (form.getProperty ("texturaDegradado", {}), t.shape.textureFrom, t.shape.textureTo, t.shape.textureGradient);
    }
    if (const auto tracks = v["pistasConColor"]; tracks.isObject())
    {
        auto readLook = [] (const juce::var& o, style::TrackLook& l)
        {
            if (! o.isObject()) return;
            l.sat = juce::jlimit (0.0f, 2.0f, (float) (double) o.getProperty ("saturacion", 100) / 100.0f);
            l.bri = juce::jlimit (-1.0f, 1.0f, (float) (double) o.getProperty ("brillo", 0) / 100.0f);
            l.con = juce::jlimit (-1.0f, 1.0f, (float) (double) o.getProperty ("contraste", 0) / 100.0f);
            l.keepBri = (bool) o.getProperty ("brilloDelTema", false);
            l.keepCon = (bool) o.getProperty ("contrasteDelTema", false);
        };
        readLook (tracks["mezclador"], t.trackMixer);
        readLook (tracks["partitura"], t.trackScore);
    }
    if (const auto ic = v["iconos"]; ic.isObject())
    {
        const auto set = ic.getProperty ("estilo", {}).toString();
        static const char* sets[] = { "clasicos", "lineas", "redondos", "rellenos", "gruesos", "planos", "pixel" };
        t.icons.set = style::Icons::Classic;
        for (int i = 0; i < (int) style::Icons::numSets; ++i)
            if (set == sets[i]) t.icons.set = i;
        const auto c = ic.getProperty ("color", {}).toString().trimCharactersAtStart ("#");
        if (c.length() == 6) t.icons.colour = juce::Colour::fromString ("ff" + c);
        t.icons.labels = (bool) ic.getProperty ("texto", true);
    }
    t.window = colour ("fondoVentana", t.window);
    t.paper = colour ("papel", t.paper);
    for (int s = 0; s < numSurfaces; ++s)
    {
        auto& l = t.surfaces[(size_t) s];
        const juce::String key = surfaceKey (s);
        const auto tex = v.getProperty (key, "ninguna").toString();
        l.kind = 0;
        for (int i = 0; i < style::Shape::numTextures; ++i)
            if (tex == style::textureId (i)) l.kind = i;
        l.amount = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty (key + "Cantidad", 30) / 100.0f);
        l.invert = (bool) v.getProperty (key + "Invertida", false);
        l.scale = juce::jlimit (0.25f, 4.0f, (float) (double) v.getProperty (key + "Zoom", 100) / 100.0f);
        readTextureGradient (v.getProperty (key + "Degradado", {}), l.from, l.to, l.gradient);
    }
    if (const auto acc = v["acentos"]; acc.isObject())
    {
        auto ac = [&acc] (const char* key, juce::Colour fallback)
        {
            const auto s = acc.getProperty (key, {}).toString().trimCharactersAtStart ("#");
            return s.length() == 6 ? juce::Colour::fromString ("ff" + s) : fallback;
        };
        t.selection = ac ("seleccion", t.selection);
        t.active = ac ("activo", t.active);
        if (! v["zonas"][zoneId (ThemeZone::LockGlow)].isObject()) // (los temas de antes solo tenían el color)
            t.setLockGlowColour (ac ("candado", t.lockGlow().colour));
    }
    if (const auto score = v["partitura"]; score.isObject())
    {
        auto sc = [&score] (const char* key, juce::Colour fallback)
        {
            const auto s = score.getProperty (key, {}).toString().trimCharactersAtStart ("#");
            return s.length() == 6 ? juce::Colour::fromString ("ff" + s) : fallback;
        };
        t.staff = sc ("pentagrama", t.staff);
        t.notes = sc ("notas", t.notes);
        t.sounding = sc ("suena", t.sounding);
        t.playhead = sc ("reproduccion", t.playhead);
        t.text = sc ("texto", t.text);
        t.hover = sc ("bajoElRaton", t.hover);
    }
    // El color de lo seleccionado en la partitura: el suyo; en un tema de antes, que no lo trae, el que salía de
    // «Lo elegido» (así se ve igual que se veía)
    {
        const auto s = v["partitura"].getProperty ("seleccionado", {}).toString().trimCharactersAtStart ("#");
        t.selected = s.length() == 6 ? juce::Colour::fromString ("ff" + s) : selectedFromAccent (t.selection);
    }
    if (const auto tex = v["texturaImagen"]; tex.isObject())
    {
        t.textureFile = juce::File::createLegalFileName (tex.getProperty ("archivo", {}).toString());
        const auto data = tex.getProperty ("datos", {}).toString();
        juce::MemoryBlock block;
        if (data.isNotEmpty() && t.textureFile.isNotEmpty() && base64::decode (data, block))
        {
            imagesDir.createDirectory();
            auto target = imagesDir.getChildFile (t.textureFile);
            juce::MemoryBlock existing;
            if (target.existsAsFile() && (! target.loadFileAsData (existing) || existing != block))
                target = target.getNonexistentSibling (false);
            if (! target.existsAsFile())
                target.replaceWithData (block.getData(), block.getSize());
            t.textureFile = target.getFileName();
        }
    }
    if (const auto img = v["imagen"]; img.isObject())
    {
        t.imageFile = juce::File::createLegalFileName (img.getProperty ("archivo", {}).toString());
        t.imageOpacity = juce::jlimit (0.0f, 1.0f, (float) (double) img.getProperty ("opacidad", 35) / 100.0f);
        t.imageMode = modeFromId (img.getProperty ("modo", {}).toString());
        const int side = t.imageMode == Theme::Tile ? 0 : 1; // (los temas de antes: el mosaico, desde la esquina; lo demás, en medio)
        t.imageAlignX = juce::jlimit (0, 2, (int) img.getProperty ("horizontal", side));
        t.imageAlignY = juce::jlimit (0, 2, (int) img.getProperty ("vertical", side));
        const auto data = img.getProperty ("datos", {}).toString();
        if (data.isNotEmpty() && t.imageFile.isNotEmpty())
        {
            // Imagen dentro del tema (importado): se guarda en la carpeta de imágenes
            juce::MemoryBlock block;
            if (base64::decode (data, block))
            {
                imagesDir.createDirectory();
                auto target = imagesDir.getChildFile (t.imageFile);
                juce::MemoryBlock existing;
                if (target.existsAsFile() && (! target.loadFileAsData (existing) || existing != block))
                    target = target.getNonexistentSibling (false);
                if (! target.existsAsFile())
                    target.replaceWithData (block.getData(), block.getSize());
                t.imageFile = target.getFileName();
            }
        }
    }
    return t;
}

bool Theme::saveTo (const juce::File& f, bool embedImage, const juce::File& imagesDir) const
{
    return f.replaceWithText (juce::JSON::toString (toVar (embedImage, imagesDir)));
}

bool Theme::loadFrom (const juce::File& f, const juce::File& imagesDir, Theme& out)
{
    const auto v = juce::JSON::parse (f.loadFileAsString());
    if (! v.isObject() || ! v.hasProperty ("zonas"))
        return false;
    out = fromVar (v, imagesDir);
    return true;
}

juce::Colour Theme::selectedFromAccent (juce::Colour accent) noexcept
{
    // Un acento muy oscuro no se distingue de las notas negras: se aclaraba hasta que se viera
    auto c = accent == juce::Colour (0xff000080) ? juce::Colour (0xff0a5fd0) : accent;
    if (c.getPerceivedBrightness() < 0.35f)
        c = c.withBrightness (juce::jmax (0.7f, c.getBrightness()));
    return c;
}

const Theme& Theme::defaultTheme()
{
    return builtIns().front();
}

std::vector<Theme>& Theme::factoryList()
{
    static std::vector<Theme> themes = []
    {
        std::vector<Theme> list;
        auto make = [&list] (const char* name, float hue, float sat, float bri, juce::Colour window, juce::Colour paper,
                             style::Shape shape, float con = 0.0f)
        {
            Theme t;
            t.name = juce::String::fromUTF8 (name);
            for (auto& z : t.zones)
                z = { hue, sat, bri, con };
            t.link.fill (1); // todas las zonas van a la par...
            t.link[(size_t) ThemeZone::Ruler] = 0; // ...menos la regla, que se queda blanca como siempre
            t.zones[(size_t) ThemeZone::Ruler] = {};
            t.link[(size_t) ThemeZone::Fields] = 0; // (y los campos y las listas, igual)
            t.zones[(size_t) ThemeZone::Fields] = {};
            for (auto z : { ThemeZone::MarksEffect, ThemeZone::MarksShown }) // (y las dinámicas: negras y grises)
            {
                t.link[(size_t) z] = 0;
                t.zones[(size_t) z] = {};
            }
            t.link[(size_t) ThemeZone::LockGlow] = 0; // (y el brillo del candado, ámbar)
            t.zones[(size_t) ThemeZone::LockGlow] = defaultZones()[(size_t) ThemeZone::LockGlow];
            t.window = window;
            t.paper = paper;
            t.shape = shape;
            list.push_back (t);
        };
        //               redondeo brillo dureza sombra volumen
        // Predeterminado: el de una instalación nueva (gris azulado, regla dorada, brillo de punto)
        list.push_back (Theme::fromVar (juce::JSON::parse (juce::String::fromUTF8 (R"JSON({"tipo":"tema-midi-score-recording-session","version":1,"nombre":"Predeterminado","zonas":{"paletas":{"tono":228,"saturacion":10,"brillo":14,"contraste":0},"mezclador":{"tono":228,"saturacion":10,"brillo":14,"contraste":0},"menu":{"tono":228,"saturacion":10,"brillo":14,"contraste":0},"barra":{"tono":228,"saturacion":10,"brillo":14,"contraste":0},"regla":{"tono":37,"saturacion":53,"brillo":52,"contraste":100}},"enlazadas":["paletas","mezclador","menu","barra"],"grupos":{"paletas":1,"mezclador":1,"menu":1,"barra":1},"forma":{"relieve":true,"redondeo":54,"brillo":60,"dureza":100,"sombra":140,"volumen":0,"tipoVolumen":0,"tipoBrillo":3,"puntoTamano":100,"puntoAnclaje":0,"puntoH":0,"puntoV":0},"iconos":{"estilo":"clasicos","color":"#293B3E","texto":false},"pistasConColor":{"mezclador":{"saturacion":94,"brillo":55,"contraste":63},"partitura":{"saturacion":200,"brillo":-10,"contraste":6}},"fondoVentana":"#5F6C72","papel":"#F4F4F2","partitura":{"pentagrama":"#505050","notas":"#000000","texto":"#000000"}})JSON")), juce::File()));
        list.push_back (Theme());   // Clásico: los grises de Midisoft
        make ("Pizarra", 210.0f, 0.30f, -0.08f, juce::Colour (0xff5a6470), juce::Colour (0xfffbfcfe), style::Shape { 0.35f, 0.35f, 0.0f, 0.8f, 0.7f });
        make ("Sepia", 35.0f, 0.38f, 0.02f, juce::Colour (0xff8a7a62), juce::Colour (0xfffbf5e8), style::Shape { 1.2f, 0.4f, 0.0f, 1.0f, 1.0f });
        make ("Menta", 150.0f, 0.26f, 0.04f, juce::Colour (0xff6f8a7c), juce::Colour (0xfff9fdfa), style::Shape { 1.8f, 0.55f, 0.2f, 0.8f, 1.1f });
        make ("Lavanda", 265.0f, 0.24f, 0.04f, juce::Colour (0xff7d7690), juce::Colour (0xfffcfbff), style::Shape { 2.0f, 0.6f, 0.0f, 0.7f, 0.9f });
        make ("Coral", 12.0f, 0.30f, 0.03f, juce::Colour (0xff92766e), juce::Colour (0xfffffaf8), style::Shape { 1.4f, 0.75f, 0.9f, 1.3f, 1.4f });
        make ("Noche", 225.0f, 0.28f, -0.62f, juce::Colour (0xff23262e), juce::Colour (0xfff6f6f2), style::Shape { 1.0f, 0.35f, 0.3f, 1.2f, 1.0f }, 0.35f);
        make ("Grafito", 220.0f, 0.10f, -0.20f, juce::Colour (0xff3a3d42), juce::Colour (0xfff4f4f2), style::Shape { 0.0f, 0.8f, 1.0f, 1.4f, 1.3f });
        // Consola: gris carbón casi neutro, relieve de bisel, poco redondeo y acentos ámbar (al estilo de
        // las mesas y consolas de estudio)
        make ("Consola", 210.0f, 0.06f, -0.55f, juce::Colour (0xff1f2124), juce::Colour (0xffeceded),
              style::Shape { 0.25f, 0.25f, 0.6f, 1.2f, 0.7f }, 0.25f);
        for (auto& t : list)
            if (t.name == "Consola")
            {
                t.shape.volumeStyle = 3;   // bisel
                t.shape.glossStyle = 3;    // línea de luz arriba
                t.selection = juce::Colour (0xffc98418);
                t.active = juce::Colour (0xfff5a623);
            }
        auto icons = [&list] (const char* name, int set, juce::Colour colour, bool labels)
        {
            for (auto& t : list)
                if (t.name == juce::String::fromUTF8 (name))
                    t.icons = { set, colour, labels };
        };
        icons ("Pizarra", style::Icons::Lines, juce::Colour (0xff2c3e57), true);
        for (auto& t : list)
            if (t.name == "Pizarra")
                t.relief = false; // plano: también hay temas sin relieve
        icons ("Menta", style::Icons::Round, juce::Colour (0xff2f7d62), true);
        icons ("Lavanda", style::Icons::Round, juce::Colour (0xff6a5a9a), true);
        icons ("Grafito", style::Icons::Lines, juce::Colour (0xff20242a), false);
        icons ("Noche", style::Icons::Lines, juce::Colour (0xffd6deee), true);
        icons ("Consola", style::Icons::Lines, juce::Colour (0xffdfe2e5), true);
        // Lo seleccionado en la partitura, en estos temas hechos a mano: lo que salía de su «Lo elegido»
        for (auto& t : list)
            t.selected = selectedFromAccent (t.selection);
        return list;
    }();
    return themes;
}

const std::vector<Theme>& Theme::builtIns() { return factoryList(); }
void Theme::setBuiltIns (std::vector<Theme> list)
{
    if (! list.empty())
        factoryList() = std::move (list);
}
} // namespace ss
