/*
  ==============================================================================
    FreezeBloom.cpp
    Freeze buffer processing with leaky integration
  ==============================================================================
*/

#include "FreezeBloom.h"

void FreezeBloom::process(juce::AudioBuffer<float>& wet, juce::AudioBuffer<float>& dry)
{
    const int n = wet.getNumSamples();
    const int channels = std::min(2, wet.getNumChannels());
    
    if (freezeOn)
    {
        // Leaky integrate wet signal into freeze buffer
        for (int ch = 0; ch < channels; ++ch)
        {
            auto* w = wet.getReadPointer(ch);
            auto* f = freezeBuf.getWritePointer(ch);
            const int bufLen = std::min(n, freezeBuf.getNumSamples());
            
            for (int i = 0; i < bufLen; ++i)
                f[i] = decay * f[i] + (1.0f - decay) * w[i];
        }
    }

    // Blend frozen bed back into wet signal
    for (int ch = 0; ch < channels; ++ch)
    {
        auto* w = wet.getWritePointer(ch);
        auto* f = freezeBuf.getReadPointer(ch);
        const int bufLen = std::min(n, freezeBuf.getNumSamples());
        
        for (int i = 0; i < bufLen; ++i)
            w[i] = (1.0f - freezeMix) * w[i] + freezeMix * f[i];
    }
}
