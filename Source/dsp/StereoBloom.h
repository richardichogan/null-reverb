/*
  ==============================================================================
    StereoBloom.h
    Stereo width enhancement with phase decorrelation
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Utilities.h"

class StereoBloom
{
public:
    void prepare(double sampleRate, int samplesPerBlock) 
    { 
        (void)samplesPerBlock;
        fs = sampleRate; 
        hp.reset();
    }
    
    void setParams(float width, float darkness)
    {
        phaseMax = MacroMap::phaseSpread(width);
        sideGain = juce::jmap(width, 0.0f, 1.0f, 1.0f, 1.15f);
        sideLowCut = juce::jmap(darkness, 0.0f, 1.0f, 150.0f, 250.0f);
        
        hp.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(fs, sideLowCut);
    }

    void process(juce::AudioBuffer<float>& audio);

private:
    double fs = 48000.0;
    float phaseMax = 0.1f, sideGain = 1.05f, sideLowCut = 180.0f;
    juce::dsp::IIR::Filter<float> hp;
};
