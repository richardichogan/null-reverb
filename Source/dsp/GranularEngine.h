/*
  ==============================================================================
    GranularEngine.h
    Low-density granular processor with pitch drift and temporal stretch
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Utilities.h"

struct Grain 
{ 
    int pos = 0; 
    int len = 0; 
    float rate = 1.0f; 
    float pitch = 0.0f; 
    float amp = 0.2f; 
    int age = 0;
};

class GranularEngine
{
public:
    void prepare(double sampleRate, int samplesPerBlock)
    {
        (void)samplesPerBlock;
        fs = sampleRate;
        ring.setSize(2, int(fs * 3.0)); // 3s circular buffer
        ring.clear();
        writeIndex = 0;
        grains.clear();
    }

    void setParams(float bloom, float drift)
    {
        grainLenMs = MacroMap::grainLenMs(bloom);
        density    = MacroMap::density(bloom);
        stretch    = MacroMap::stretch(bloom);
        pitchCents = MacroMap::pitchCents(drift);
    }

    void process(juce::AudioBuffer<float>& audio);

private:
    double fs = 48000.0;
    juce::AudioBuffer<float> ring;
    int writeIndex = 0;

    float grainLenMs = 160.0f, density = 6.0f, stretch = 2.0f, pitchCents = 18.0f;

    std::vector<Grain> grains;

    float centsToRatio(float c) const { return std::pow(2.0f, c / 1200.0f); }
};
