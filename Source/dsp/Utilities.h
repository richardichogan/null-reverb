/*
  ==============================================================================
    Utilities.h
    Ambient Cloud Engine - Helper Functions and Macro Mappings
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>

inline float mixRange(float a, float b, float t) 
{ 
    return a + (b - a) * juce::jlimit(0.0f, 1.0f, t); 
}

struct MacroMap
{
    // Map macro values into internal ranges (tune as needed)
    static int   fftSize(float bloom) { return (bloom > 0.6f) ? 4096 : 2048; }
    static int   hopSize(int N)       { return N / 8; }

    static float sigmaF(float bloom)  { return mixRange(2.0f, 12.0f, bloom); }
    // Alpha for Allpass diffusion (0.4 to 0.8 range is safe and effective)
    static float alpha(float bloom, float damp) { return mixRange(0.4f, 0.8f, bloom) * (1.0f - damp * 0.15f); }
    static float gamma(float darkness){ return mixRange(0.0f, 1.0f, darkness); } // Reduced max darkness

    static float grainLenMs(float bloom) { return mixRange(100.0f, 500.0f, bloom); } // Longer grains
    static float density(float bloom)    { return mixRange(20.0f, 60.0f, bloom); }   // Much higher density
    static float stretch(float bloom)    { return mixRange(1.0f, 2.0f, bloom); }     // Less extreme stretch
    static float pitchCents(float drift) { return mixRange(5.0f, 20.0f, drift); }    // Subtle drift

    static float modalR(float damp)      { return mixRange(0.97f, 0.9999f, 1.0f - damp); }
    static float modalLfo(float drift)   { return mixRange(0.005f, 0.03f, drift); }

    static float phaseSpread(float width){ return mixRange(0.0f, 0.3f, width); }
};
