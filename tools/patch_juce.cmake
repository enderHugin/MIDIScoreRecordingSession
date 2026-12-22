# patch_juce.cmake
# Arreglos para JUCE 8.0.4 en el programa de escritorio. Se aplica al descargar JUCE, o a la copia de
# -DJUCE_DIR. Se puede ejecutar más de una vez (lo ya arreglado no se toca).
#   cmake -DJUCE_SRC=ruta/a/JUCE -P tools/patch_juce.cmake
if(NOT JUCE_SRC)
    set(JUCE_SRC "${CMAKE_CURRENT_SOURCE_DIR}") # (con -P, la carpeta desde la que se ejecuta)
endif()

function(patch_juce rel old new mark)
    set(f "${JUCE_SRC}/${rel}")
    file(READ "${f}" s)
    string(FIND "${s}" "${mark}" done)
    if(NOT done EQUAL -1)
        return()
    endif()
    string(REPLACE "\r\n" "\n" s "${s}") # (en Windows, git puede haberlo bajado con CRLF)
    string(FIND "${s}" "${old}" pos)
    if(pos EQUAL -1)
        message(FATAL_ERROR "patch_juce: no encuentro en ${rel}:\n${old}")
    endif()
    string(REPLACE "${old}" "${new}" s "${s}")
    file(WRITE "${f}" "${s}")
    message(STATUS "patch_juce: arreglado ${rel}")
endfunction()

# Un diálogo abierto (modal) que solo se ha minimizado, con la ventana principal de la que cuelga, sigue
# abierto. JUCE lo daba por cerrado (como si se hubiera pulsado Cancelar): en Linux, donde los diálogos
# cuelgan de la ventana principal y se minimizan con ella, minimizar el programa cerraba lo que hubiera
# abierto.
patch_juce("modules/juce_gui_basics/components/juce_ModalComponentManager.cpp"
[=[    void componentVisibilityChanged() override
    {
        if (! component->isShowing())
            cancel();
    }
]=]
[=[    void componentVisibilityChanged() override
    {
        if (! component->isShowing() && ! isOnlyMinimised())
            cancel();
    }

    // MSRS: visible, pero con su ventana minimizada (con la principal): sigue abierto
    bool isOnlyMinimised() const
    {
        for (auto* c = component; c != nullptr; c = c->getParentComponent())
            if (! c->isVisible())
                return false;

        auto* peer = component->getPeer();
        return peer != nullptr && peer->isMinimised();
    }
]=]
"isOnlyMinimised")

# La rueda sobre una lista desplegable (ComboBox): una muesca, un elemento. JUCE sumaba la rueda y solo
# cambiaba al pasar de 1: en Linux una muesca vale 0,98 (la primera se perdía: había que girar dos veces)
# y en Windows 2,3 (saltaba dos elementos).
patch_juce("modules/juce_gui_basics/widgets/juce_ComboBox.cpp"
[=[        mouseWheelAccumulator += wheel.deltaY * 5.0f;

        while (mouseWheelAccumulator > 1.0f)
        {
            mouseWheelAccumulator -= 1.0f;
            nudgeSelectedItem (-1);
        }

        while (mouseWheelAccumulator < -1.0f)
        {
            mouseWheelAccumulator += 1.0f;
            nudgeSelectedItem (1);
        }]=]
[=[        // MSRS: una muesca de la rueda = un elemento. Antes hacía falta pasar de 1: en Linux (50/256 por
        // muesca, x5 = 0,98) la primera muesca se perdía, y en Windows (120/256) saltaba de dos en dos.
        // Los pasos pequeños (trackpad) se van sumando hasta llegar a uno
        mouseWheelAccumulator += wheel.deltaY * 5.0f;

        if (std::abs (mouseWheelAccumulator) >= 0.9f)
        {
            nudgeSelectedItem (mouseWheelAccumulator > 0.0f ? -1 : 1);
            mouseWheelAccumulator = 0.0f;
        }]=]
"MSRS: una muesca")

# Alt con Mayús ya pulsada (Linux): X11 llama entonces «Meta» a esa misma tecla y JUCE no la reconocía como
# Alt: no funcionaba ningún atajo con Mayús+Alt si se pulsaba antes Mayús (p. ej. Ctrl+Mayús+Alt+F12)
patch_juce("modules/juce_gui_basics/native/juce_XWindowSystem_linux.cpp"
[=[        case XK_Alt_L:
        case XK_Alt_R:     modifier = ModifierKeys::altModifier; break;]=]
[=[        case XK_Meta_L:    // MSRS: Alt con Mayús pulsada
        case XK_Meta_R:
        case XK_Alt_L:
        case XK_Alt_R:     modifier = ModifierKeys::altModifier; break;]=]
"MSRS: Alt con Mayús pulsada")
