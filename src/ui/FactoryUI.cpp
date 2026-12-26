// FactoryUI.cpp
// Lo de fábrica, desde el programa de su dueño: la página de Configuración y lo que piden las ventanas de los sonidos
#include "MainComponent.h"
#include "FactoryPage.h"
#include "FactorySounds.h"
#include "FactoryThemes.h"
#include "../audio/BasicSynth.h"
#include "../model/GeneralMidi.h"

namespace ss
{
juce::String libraryTestServer(); // (MainComponent.cpp)

namespace
{
void message (const juce::String& title, const juce::String& text)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, title, text);
}

void ask (const juce::String& title, const juce::String& text, const juce::String& yes, std::function<void()> then)
{
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, title, text, yes, txt ("Cancelar"), nullptr,
                                        juce::ModalCallbackFunction::create ([then = std::move (then)] (int r) { if (r == 1) then(); }));
}

void askText (const juce::String& title, const juce::String& text, const juce::String& initial, const juce::String& yes, std::function<void (juce::String)> then)
{
    auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", initial);
    w->addButton (yes, 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (txt ("Cancelar"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, then = std::move (then)] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (r == 1 && name.isNotEmpty()) then (name);
    }), true);
    if (auto* ed = w->getTextEditor ("name")) { ed->grabKeyboardFocus(); ed->selectAll(); }
}

juce::String count (int n, const char* one, const char* many) { return juce::String (n) + " " + txt (n == 1 ? one : many); }

/** Cambia el que se llame igual o, si no hay, lo pone al final. */
template <typename T, typename SameName>
void put (std::vector<T>& list, const T& what, SameName same)
{
    for (auto& x : list)
        if (same (x)) { x = what; return; }
    list.push_back (what);
}

void putFm (std::vector<SynthPatch>& list, const SynthPatch& p) { put (list, p, [&p] (const SynthPatch& x) { return x.name == p.name; }); }
void putBank (std::vector<dx7bank::Bank>& list, dx7bank::Bank b)
{
    b.file = juce::File();
    b.factory = true;
    put (list, b, [&b] (const dx7bank::Bank& x) { return x.name == b.name; });
}
} // namespace

bool MainComponent::isFactoryOwner()
{
    return factorySoundsClient.token.isNotEmpty() && factorySoundsClient.me.equalsIgnoreCase (factorythemes::owner)
        && factorySoundsClient.token == settings.getUserSettings()->getValue ("bibliotecaToken");
}

void MainComponent::checkFactoryOwner()
{
    // ¿De quién es la cuenta que hay puesta? (solo decide si se enseña: escribirlo lo decide GitHub)
    const auto token = settings.getUserSettings()->getValue ("bibliotecaToken");
    if (token == factorySoundsClient.token && (token.isEmpty() || factorySoundsClient.me.isNotEmpty()))
        return;
    factorySoundsClient.token = token;
    factorySoundsClient.me.clear();
    if (const auto server = libraryTestServer(); server.isNotEmpty())
    {
        factorySoundsClient.api = server + "/api";
        factorySoundsClient.raw = server + "/raw";
    }
    if (token.isNotEmpty())
        factorySoundsClient.verify ([] (juce::String, juce::String) {});
}

void MainComponent::setupFactorySounds()
{
    auto& h = factory::hooks();
    h.mine = [this] { return isFactoryOwner(); };
    h.saveFm = [this] (const SynthPatch& sound)
    {
        auto p = sound;
        p.generalMidi = false;
        askText (txt ("A los sonidos FM de fábrica"), txt ("Con qué nombre sale, en los programas de todos (si ya hay uno con ese nombre, se cambia por este):"),
                 p.name, txt ("Guardar para todos"), [this, p] (juce::String name)
        {
            auto now = p;
            now.name = name;
            editFactorySounds ([now] (factorysounds::Content& c) { putFm (c.fm, now); }, "Sonido FM de fabrica: " + name);
        });
    };
    h.saveFm6 = [this] (const Dx7Voice& voice, int bank)
    {
        const auto name = juce::String (voice.name());
        if (bank < 0)
        {
            askText (txt ("Banco de fábrica nuevo"), txt ("Nombre del banco, para todos. Empieza con «") + name + txt ("»:"), {}, txt ("Crear para todos"),
                     [this, voice] (juce::String bankName)
            {
                editFactorySounds ([voice, bankName] (factorysounds::Content& c) { putBank (c.fm6, { bankName, {}, { voice }, true }); },
                                   "Banco FM6 de fabrica: " + bankName);
            });
            return;
        }
        const auto banks = dx7bank::factoryBanks();
        if (bank >= (int) banks.size()) return;
        const auto bankName = banks[(size_t) bank].name;
        const auto& voices = banks[(size_t) bank].voices;
        const bool there = std::any_of (voices.begin(), voices.end(), [&] (const Dx7Voice& v) { return v.name() == voice.name(); });
        ask (txt ("Al banco de fábrica"), txt ("«") + name + (there ? txt ("» ya está en «") : txt ("» se añade a «")) + bankName
             + (there ? txt ("»: se cambia por este, para todos.") : txt ("», para todos.")), txt ("Guardar para todos"), [this, voice, bankName]
        {
            editFactorySounds ([voice, bankName] (factorysounds::Content& c)
            {
                for (auto& b : c.fm6)
                    if (b.name == bankName) put (b.voices, voice, [&] (const Dx7Voice& v) { return v.name() == voice.name(); });
            }, "Sonido FM6 de fabrica: " + juce::String (voice.name()));
        });
    };
    h.saveFm6Bank = [this] (const juce::String& name, const std::vector<Dx7Voice>& voices)
    {
        askText (txt ("Banco a los de fábrica"), txt ("Lo tendrán todos (que sean sonidos que se puedan repartir). Nombre del banco; si ya hay uno que se llame así, se cambia por este:"),
                 name, txt ("Guardar para todos"), [this, voices] (juce::String bankName)
        {
            editFactorySounds ([voices, bankName] (factorysounds::Content& c) { putBank (c.fm6, { bankName, {}, voices, true }); }, "Banco FM6 de fabrica: " + bankName);
        });
    };
    h.removeFm6 = [this] (int bank, int row)
    {
        const auto banks = dx7bank::factoryBanks();
        if (bank < 0 || bank >= (int) banks.size() || row < 0 || row >= (int) banks[(size_t) bank].voices.size()) return;
        const auto bankName = banks[(size_t) bank].name;
        const auto name = banks[(size_t) bank].voices[(size_t) row].name();
        if (banks[(size_t) bank].voices.size() < 2)
        {
            message (txt ("Bancos de fábrica"), txt ("Es el único sonido del banco. Para quitar el banco entero: Configuración › De fábrica."));
            return;
        }
        ask (txt ("Quitar de los de fábrica"), txt ("¿Quitar «") + juce::String (name) + txt ("» del banco «") + bankName + txt ("», para todos?\n(Las pistas que lo usan lo conservan.)"),
             txt ("Quitar para todos"), [this, bankName, name]
        {
            editFactorySounds ([bankName, name] (factorysounds::Content& c)
            {
                for (auto& b : c.fm6)
                    if (b.name == bankName)
                        if (auto it = std::find_if (b.voices.begin(), b.voices.end(), [&] (const Dx7Voice& v) { return v.name() == name; }); it != b.voices.end())
                            b.voices.erase (it);
            }, "Sonido FM6 de fabrica quitado: " + juce::String (name));
        });
    };
    factorysounds::loadCached (stateFile (factorysounds::fileName));
}

void MainComponent::editFactorySounds (std::function<void (factorysounds::Content&)> change, const juce::String& what, std::function<void()> then)
{
    if (factoryBusy)
    {
        message (txt ("De fábrica"), txt ("Aún se está guardando el cambio anterior. Espera un momento."));
        return;
    }
    factoryBusy = true;
    factoryState = txt ("Guardando para todos...");
    factorysounds::edit (factorySoundsClient, stateFile (factorysounds::fileName), std::move (change), what,
                         [safe = juce::Component::SafePointer<MainComponent> (this), then] (bool ok, juce::String error)
    {
        if (safe == nullptr) return;
        safe->factoryBusy = false;
        safe->factoryState = ok ? txt ("Guardado a las ") + juce::Time::getCurrentTime().formatted ("%H:%M") + txt (". Los demás lo tendrán la próxima vez que abran el programa.")
                                : txt ("No se pudo guardar: ") + error;
        safe->statusNotice = txt ("De fábrica: ") + safe->factoryState;
        safe->statusNoticeUntil = juce::Time::getMillisecondCounter() + 9000;
        safe->updateStatus();
        if (ok && then) then();
        if (! ok) message (txt ("De fábrica"), safe->factoryState);
        factory::changes().sendChangeMessage(); // (las listas y sus botones)
    });
}

std::unique_ptr<juce::Component> MainComponent::createFactoryPage()
{
    using factorysounds::Content;
    auto p = std::make_unique<SettingsPage>();
    p->heading (txt ("Lo que traen los programas de todos"));
    p->note (txt ("Esto solo lo ves tú. Se guarda en tu espacio de GitHub, donde nadie más puede escribir, y cada programa lo mira al abrirse. "
                  "Al que tenga puesto un tema o un sonido, no le cambia."));
    p->note ({}, [this] { return factoryState.isNotEmpty() ? factoryState : txt ("Cada cambio se guarda al momento."); }); // (siempre algo: que la página no se corra)

    p->heading (txt ("Temas"));
    p->button (txt ("Temas de fábrica..."), [this] { leaveConfigFor ([this] { invoke (cmdThemes); }); },
               txt ("En la ventana de Temas, con el botón derecho sobre uno: añadirlo a los de fábrica, guardar en él los cambios, renombrarlo, ordenarlo o quitarlo."));

    auto busy = [this] { return factoryBusy; };
    auto listenTo = [this] (const juce::String& extension, std::function<void (const juce::File&)> write)
    {
        const auto f = stateFile (("de-fabrica-prueba" + extension).toRawUTF8());
        write (f);
        juce::String why;
        if (! previewPlayFile (f, why) && why.isNotEmpty()) message (txt ("Escuchar"), why);
    };
    // Los sonidos FM
    {
        FactoryList::Host h;
        h.busy = busy;
        h.names = []
        {
            juce::StringArray names;
            for (auto& s : SynthPatch::builtIns()) names.add (s.name);
            return names;
        };
        auto addSound = [this] (SynthPatch s) { factory::hooks().saveFm (s); juce::ignoreUnused (this); };
        h.additions = [this, addSound]
        {
            std::vector<FactoryList::Addition> all;
            if (const auto* t = project.track())
                if (auto* synth = dynamic_cast<BasicSynth*> (engine.getProcessor (t->id)); synth != nullptr && ! synth->isGeneralMidi() && ! t->usesMidiOutput())
                    all.push_back ({ txt ("El de la pista «") + t->name + txt ("»: ") + synth->getPatch().name + "...", [addSound, s = synth->getPatch()] { addSound (s); } });
            auto files = BasicSynth::soundsFolder().findChildFiles (juce::File::findFiles, false, "*.json");
            files.sort();
            if (! files.isEmpty()) all.push_back ({ txt ("Tus sonidos"), {} });
            for (auto& f : files)
                all.push_back ({ f.getFileNameWithoutExtension() + "...", [addSound, f] { if (SynthPatch s; SynthPatch::loadFrom (f, s)) addSound (s); } });
            all.push_back ({ txt ("De un archivo"), {} });
            all.push_back ({ txt ("Abrir (.json, .sonidofm)..."), [this, addSound]
            {
                chooser = std::make_unique<juce::FileChooser> (txt ("Un sonido FM"), juce::File(), "*.json;*.sonidofm");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [addSound] (const juce::FileChooser& fc)
                {
                    SynthPatch s;
                    if (! fc.getResult().existsAsFile()) return;
                    if (SynthPatch::loadFrom (fc.getResult(), s)) addSound (s);
                    else message (txt ("De fábrica"), txt ("Ese archivo no es un sonido FM."));
                });
            } });
            return all;
        };
        h.rename = [this] (int i, const juce::String& name)
        {
            const auto old = SynthPatch::builtIns()[(size_t) i].name;
            editFactorySounds ([old, name] (Content& c) { for (auto& s : c.fm) if (s.name == old) { s.name = name; break; } }, "Sonido FM de fabrica renombrado: " + name);
        };
        h.move = [this] (int i, int by)
        {
            const auto name = SynthPatch::builtIns()[(size_t) i].name;
            editFactorySounds ([name, by] (Content& c)
            {
                for (int k = 0; k < (int) c.fm.size(); ++k)
                    if (c.fm[(size_t) k].name == name)
                    {
                        if (k + by >= 0 && k + by < (int) c.fm.size()) std::swap (c.fm[(size_t) k], c.fm[(size_t) (k + by)]);
                        break;
                    }
            }, "Sonidos FM de fabrica: orden");
        };
        h.remove = [this] (int i)
        {
            const auto name = SynthPatch::builtIns()[(size_t) i].name;
            ask (txt ("Quitar de los de fábrica"), txt ("¿Quitar «") + name + txt ("» de los sonidos FM de fábrica, para todos?\n(Las pistas que lo usan lo conservan.)"),
                 txt ("Quitar para todos"), [this, name]
            {
                editFactorySounds ([name] (Content& c)
                {
                    if (auto it = std::find_if (c.fm.begin(), c.fm.end(), [&] (const SynthPatch& s) { return s.name == name; }); it != c.fm.end()) c.fm.erase (it);
                }, "Sonido FM de fabrica quitado: " + name);
            });
        };
        h.listen = [listenTo] (int i) { listenTo (".sonidofm", [i] (const juce::File& f) { SynthPatch::builtIns()[(size_t) i].saveTo (f); }); };
        p->heading (txt ("Sonidos FM"));
        p->note (txt ("Para retocar uno: ponlo en una pista, cámbialo en su ventana y, en «Guardar como... ▾», guárdalo entre los de fábrica con el mismo nombre."));
        p->panel (std::make_unique<FactoryList> (std::move (h)), 224);
    }
    // El mapa General MIDI del set OPL
    {
        p->heading (txt ("General MIDI, set OPL (con el que empieza todo el mundo)"));
        p->note ({}, []
        {
            const auto& c = factorysounds::current();
            if (c.gm.empty() && c.drums.empty()) return txt ("Ahora: el del programa, sin cambios.");
            juce::StringArray names;
            for (auto& entry : c.gm) names.add (juce::String (entry.first + 1) + " " + gmInstrumentName (entry.first));
            if (names.size() > 10) { const int more = names.size() - 10; names.removeRange (10, more); names.add (txt ("y ") + juce::String (more) + txt (" más")); }
            if (! c.drums.empty()) names.add (count ((int) c.drums.size(), "golpe", "golpes") + txt (" de batería"));
            return txt ("Cambiado sobre el del programa: ") + names.joinIntoString (", ") + ".";
        });
        p->button (txt ("Poner mi mapa para todos..."), [this]
        {
            const auto gm = gmmap::customPatchesNow();
            const auto drums = gmmap::customDrumsNow();
            if (gm.empty() && drums.empty())
            {
                message (txt ("Mapa de fábrica"), txt ("Tu mapa no tiene cambios. Para cambiar un instrumento: en la ventana de un sonido FM, «Mapa GM ▾ › Usar este sonido para...»."));
                return;
            }
            ask (txt ("Mapa de fábrica"), txt ("Cambian, para todos, ") + count ((int) gm.size(), "instrumento", "instrumentos") + " y " + count ((int) drums.size(), "golpe", "golpes")
                 + txt (" de batería del set OPL. Las pistas GM OPL de cualquier obra sonarán con ellos."), txt ("Poner para todos"), [this, gm, drums]
            {
                editFactorySounds ([gm, drums] (Content& c)
                {
                    for (auto& [program, patch] : gm) c.gm[program] = patch;
                    for (auto& [note, recipe] : drums) c.drums[note] = recipe;
                }, "Mapa General MIDI de fabrica", [] { gmmap::resetAll(); }); // (ya son los de fábrica: dejan de ser cambios tuyos)
            });
        }, txt ("Los instrumentos que hayas cambiado en tu mapa (Configuración › Sonidos General MIDI)."));
        p->button (txt ("Volver al del programa..."), [this]
        {
            ask (txt ("Mapa de fábrica"), txt ("El set OPL de todos vuelve a ser el que trae el programa. Se pierden los cambios que hubiera."), txt ("Volver, para todos"), [this]
            {
                editFactorySounds ([] (Content& c) { c.gm.clear(); c.drums.clear(); }, "Mapa General MIDI de fabrica: el del programa");
            });
        });
    }
    // Los bancos de FM de seis operadores
    {
        FactoryList::Host h;
        h.busy = busy;
        h.names = []
        {
            juce::StringArray names;
            for (auto& b : dx7bank::factoryBanks()) names.add (b.name);
            return names;
        };
        h.additions = [this]
        {
            std::vector<FactoryList::Addition> all;
            bool header = false;
            for (auto& b : dx7bank::all())
                if (! b.factory)
                {
                    if (! header) all.push_back ({ txt ("Tus bancos"), {} });
                    header = true;
                    all.push_back ({ b.name + " (" + juce::String ((int) b.voices.size()) + ")...", [b] { factory::hooks().saveFm6Bank (b.name, b.voices); } });
                }
            all.push_back ({ txt ("De un archivo"), {} });
            all.push_back ({ txt ("Abrir (.syx)..."), [this]
            {
                chooser = std::make_unique<juce::FileChooser> (txt ("Un banco del DX7"), juce::File(), "*.syx");
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (! f.existsAsFile()) return;
                    std::vector<Dx7Voice> voices;
                    juce::String why;
                    if (dx7bank::readFile (f, voices, why)) factory::hooks().saveFm6Bank (f.getFileNameWithoutExtension(), voices);
                    else message (txt ("De fábrica"), why);
                });
            } });
            return all;
        };
        auto nameAt = [] (int i) { return dx7bank::factoryBanks()[(size_t) i].name; };
        h.rename = [this, nameAt] (int i, const juce::String& name)
        {
            editFactorySounds ([old = nameAt (i), name] (Content& c) { for (auto& b : c.fm6) if (b.name == old) { b.name = name; break; } }, "Banco FM6 de fabrica renombrado: " + name);
        };
        h.move = [this, nameAt] (int i, int by)
        {
            editFactorySounds ([name = nameAt (i), by] (Content& c)
            {
                for (int k = 0; k < (int) c.fm6.size(); ++k)
                    if (c.fm6[(size_t) k].name == name)
                    {
                        if (k + by >= 0 && k + by < (int) c.fm6.size()) std::swap (c.fm6[(size_t) k], c.fm6[(size_t) (k + by)]);
                        break;
                    }
            }, "Bancos FM6 de fabrica: orden");
        };
        h.remove = [this, nameAt] (int i)
        {
            const auto name = nameAt (i);
            ask (txt ("Quitar de los de fábrica"), txt ("¿Quitar el banco «") + name + txt ("», para todos?\n(Las pistas que usan sus sonidos los conservan.)"), txt ("Quitar para todos"), [this, name]
            {
                editFactorySounds ([name] (Content& c)
                {
                    if (auto it = std::find_if (c.fm6.begin(), c.fm6.end(), [&] (const dx7bank::Bank& b) { return b.name == name; }); it != c.fm6.end()) c.fm6.erase (it);
                }, "Banco FM6 de fabrica quitado: " + name);
            });
        };
        p->heading (txt ("Bancos de FM de seis operadores (DX7)"));
        p->note (txt ("Lo de dentro de un banco se cambia en la ventana de un sonido FM6: «Guardar como... ▾» y «Eliminar...», con el banco de fábrica a la vista."));
        p->panel (std::make_unique<FactoryList> (std::move (h)), 190);
    }
    return p;
}
} // namespace ss
