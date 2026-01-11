/*
  ==============================================================================
    GranularEngine.cpp
    Granular texture generation with Hann windowing
  ==============================================================================
*/

#include "GranularEngine.h"

void GranularEngine::process(juce::AudioBuffer<float>& audio)
{
    const int numSamples = audio.getNumSamples();
    const int ringLen = ring.getNumSamples();
    const int channels = std::min(2, audio.getNumChannels());

    // Write input into ring buffer
    for (int ch = 0; ch < channels; ++ch)
    {
        auto* in = audio.getReadPointer(ch);
        auto* r  = ring.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            r[(writeIndex + i) % ringLen] = in[i];
        }
    }

    // Spawn new grains (Poisson-ish distribution)
    const float grainsPerSample = density / static_cast<float>(fs);
    auto& random = juce::Random::getSystemRandom();
    
    for (int i = 0; i < numSamples; ++i)
    {
        if (random.nextFloat() < grainsPerSample && grains.size() < 64)
        {
            Grain g;
            g.len = static_cast<int>((grainLenMs / 1000.0f) * fs);
            g.pos = (writeIndex - random.nextInt(juce::jmax(1, ringLen / 4)) + ringLen) % ringLen;
            g.rate = 1.0f / stretch;
            g.pitch = centsToRatio(random.nextFloat() * 2.0f * pitchCents - pitchCents);
            g.amp = 0.5f; // Increased amplitude for more presence
            g.age = 0;
            grains.push_back(g);
        }
    }

    // Clear output buffer (we'll blend grains back in)
    // Also mix in some dry signal to maintain body if density is low
    for (int ch = 0; ch < channels; ++ch)
    {
        auto* in = audio.getReadPointer(ch);
        auto* out = audio.getWritePointer(ch);
        
        // Pass through 40% of the input signal to ensure continuity
        // This prevents the "silence between grains" issue
        for (int i = 0; i < numSamples; ++i)
            out[i] = in[i] * 0.4f;
    }

    // Render active grains with Hann window
    for (auto& g : grains)
    {
        const int samplesToRender = std::min(numSamples, g.len - g.age);
        
        for (int n = 0; n < samplesToRender; ++n)
        {
            const float progress = static_cast<float>(g.age + n) / static_cast<float>(g.len);
            const float w = 0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * progress);
            
            for (int ch = 0; ch < channels; ++ch)
            {
                auto* r = ring.getReadPointer(ch);
                auto* out = audio.getWritePointer(ch);
                
                const int readIdx = static_cast<int>(g.pos + (g.age + n) * g.rate * g.pitch) % ringLen;
                const float s = r[(readIdx + ringLen) % ringLen];
                
                out[n] += g.amp * w * s;
            }
        }
        
        g.age += samplesToRender;
    }

    // Remove finished grains
    grains.erase(
        std::remove_if(grains.begin(), grains.end(), 
            [](const Grain& gr) { return gr.age >= gr.len; }),
        grains.end()
    );

    // Advance write position
    writeIndex = (writeIndex + numSamples) % ringLen;
}
