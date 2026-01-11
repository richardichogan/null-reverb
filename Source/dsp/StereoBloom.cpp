/*
  ==============================================================================
    StereoBloom.cpp
    Mid/Side processing for stereo width enhancement
  ==============================================================================
*/

#include "StereoBloom.h"

void StereoBloom::process(juce::AudioBuffer<float>& audio)
{
    if (audio.getNumChannels() < 2) 
        return;

    const int n = audio.getNumSamples();
    auto* L = audio.getWritePointer(0);
    auto* R = audio.getWritePointer(1);

    // Allocate M/S buffers
    std::vector<float> M(n), S(n);
    
    // Encode to Mid/Side
    for (int i = 0; i < n; ++i) 
    { 
        M[i] = 0.5f * (L[i] + R[i]); 
        S[i] = 0.5f * (L[i] - R[i]); 
    }

    // Process Side channel: high-pass and gain
    juce::AudioBuffer<float> tmp(1, n);
    std::memcpy(tmp.getWritePointer(0), S.data(), sizeof(float) * n);
    
    juce::dsp::AudioBlock<float> block(tmp);
    juce::dsp::ProcessContextReplacing<float> ctx(block);
    hp.process(ctx);
    
    for (int i = 0; i < n; ++i) 
        S[i] = tmp.getWritePointer(0)[i] * sideGain;

    // Subtle phase randomization for decorrelation
    auto& random = juce::Random::getSystemRandom();
    for (int i = 0; i < n; ++i)
        S[i] += 0.001f * std::sin(random.nextFloat() * phaseMax);

    // Decode back to L/R
    for (int i = 0; i < n; ++i)
    {
        L[i] = M[i] + S[i];
        R[i] = M[i] - S[i];
    }
}
