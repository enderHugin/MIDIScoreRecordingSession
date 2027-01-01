// FileAssociations.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ss
{
/** Tipos de archivo que abre el programa con doble clic (en Windows, para el usuario actual,
    sin permisos de administrador). Windows no deja que un programa se ponga él solo como el de
    siempre si el usuario ya eligió otro: en ese caso se abre la página de Windows para elegirlo. */
namespace assoc
{
struct Type
{
    juce::String progId, description;
    juce::StringArray extensions;
    bool own; // .session: nuestro; .mid: de cualquiera
};
const std::vector<Type>& types();

enum class State { Ours, Other, Nobody };
/** Quién abre esa extensión: nosotros, otro programa (con su nombre en 'who') o nadie. */
State stateOf (const juce::String& extension, juce::String& who);
/** Registra el tipo (aparece en "Abrir con") y, si Windows lo deja, lo pone como el de siempre.
    Devuelve las extensiones que hay que confirmar en Windows. */
juce::StringArray associate (const Type& type);
/** Deja de ser el programa de siempre para ese tipo (sigue en "Abrir con"). */
void dissociate (const Type& type);
/** Abre la configuración de Windows (Aplicaciones predeterminadas) en la página del programa. */
void openWindowsDefaults();
/** Quita lo que versiones anteriores registraron para las obras .sesion (ya no se asocian). */
void removeObsolete();
/** ¿Se pueden marcar aquí? (En Windows, salvo en la versión de la tienda.) */
bool supported();
/** Versión de la tienda: los tipos los declara el paquete y Windows los conoce sin tocar el registro. */
bool declaredByPackage();
} // namespace assoc

class FileAssociationsPanel : public juce::Component
{
public:
    FileAssociationsPanel();
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void refresh();
    juce::Label intro;
    juce::OwnedArray<juce::ToggleButton> toggles;
    juce::OwnedArray<juce::Label> states;
    juce::TextButton windowsButton;
};
} // namespace ss
