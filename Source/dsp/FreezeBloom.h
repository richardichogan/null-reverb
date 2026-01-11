/*
  ==============================================================================
    FreezeBloom.h
    Spectral freeze/hold with gentle decay for ambient bed layer
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>

class FreezeBloom
{
public:
    void prepare(double sampleRate, int samplesPerBlock)
    {
        (void)samplesPerBlock;
        fs = sampleRate;
        freezeBuf.setSize(2, static_cast<int>(fs * 2.0)); // 2s freeze buffer
        freezeBuf.clear();
    }

    void setParams(float mix, bool on, float darkness, float damp)
    { 
        (void)darkness;
        freezeMix = mix; 
        freezeOn = on; 
        decay = juce::jmap(damp, 0.0f, 1.0f, 0.995f, 0.97f); 
    }

    void process(juce::AudioBuffer<float>& wet, juce::AudioBuffer<float>& dry);

private:
    double fs = 48000.0;
    juce::AudioBuffer<float> freezeBuf;
    float freezeMix = 0.0f, decay = 0.99f;
    bool freezeOn = false;
};
