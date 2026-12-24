// EffectKinds.h
#pragma once
#include <juce_core/juce_core.h>

namespace ss::effects
{
/** Los tipos de efecto en que se agrupan los plugins. */
enum class Kind { Reverb, Delay, Modulation, Dynamics, Equaliser, Filter, Distortion, Pitch, Stereo, Restoration, Meter, Strip, Tools, Other, count };

const char* kindName (Kind);
/** De qué tipo es, por su nombre y por la categoría que dice el propio plugin («Fx|Reverb»). */
Kind kindOf (const juce::String& name, const juce::String& maker, const juce::String& category);
/** La marca, siempre escrita igual («iZotope, Inc.» e «iZotope» son la misma). */
juce::String makerOf (const juce::String& manufacturer);
} // namespace ss::effects
