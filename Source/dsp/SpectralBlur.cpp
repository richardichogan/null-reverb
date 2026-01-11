/*
  ==============================================================================
    SpectralBlur.cpp
    Ambient Bloom - Clean Implementation (v1.11.00)
    High Density Reverberator
  ==============================================================================
*/

#include "SpectralBlur.h"

// Helper for soft clipping
static inline float softClip(float x)
{
    if (x < -3.0f) return -1.0f;
    if (x > 3.0f) return 1.0f;
    return std::tanh(x);
}

void SpectralBlur::prepare(double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    
    // Tank A (Left)
    delayA.resize((int)(sampleRate * 0.150)); // 150ms tank
    int delaysA[] = { 379, 1109, 2963, 4421 }; // Allpass lengths
    for(int i=0; i<4; ++i) apA[i].resize(delaysA[i]);
    
    // Tank B (Right)
    delayB.resize((int)(sampleRate * 0.176)); // 176ms tank
    int delaysB[] = { 461, 1277, 3181, 4639 }; 
    for(int i=0; i<4; ++i) apB[i].resize(delaysB[i]);
    
    // Input Diffusers
    int preDelays[] = { 223, 337, 577, 761 };
    for(int i=0; i<4; ++i) preDiff[i].resize(preDelays[i]);
    
    lpfA = 0.0f;
    lpfB = 0.0f;
    initialized = true;
}

// "darkness" parameter is now repurposed as "attack" (smear/fade-in)
// Low value = Sharp/Percussive
// High value = Slow/Cloudy
void SpectralBlur::setParams(float bloom, float drift, float darkness, float damp)
{
    // Bloom (Void) controls decay time
    decay = juce::jmap(bloom, 0.5f, 0.99f); 
    if (bloom > 0.95f) decay = 0.999f; // Infinite-ish mode
    
    // Bloom determines amount of signal sent to tank (input gain vs wet mix)
    bloomAmt = bloom;
    
    // Attack (via darkness param) controls diffusion amount
    // 0.0 -> 0.5 (sharp)
    // 1.0 -> 0.85 (super smear)
    diffusion = juce::jmap(darkness, 0.5f, 0.825f);

    // Damping
    damping = damp; 
    
    // Modulation
    // "Drift" - slow down the rate, increase the depth for a "Tape Warble" feel
    globalDepth = juce::jmap(drift, 0.0f, 12.0f); // Deeper modulation (up to 12 samples)
    float rateHz = juce::jmap(drift, 0.05f, 0.4f); // Slower rates (0.05Hz - 0.4Hz)
    globalRate = (float)(rateHz * 6.28318530718 / fs);
}

void SpectralBlur::process(juce::AudioBuffer<float>& audio)
{
    if (!initialized) return;

    auto* L = audio.getWritePointer(0);
    auto* R = (audio.getNumChannels() > 1) ? audio.getWritePointer(1) : nullptr;
    const int numSamples = audio.getNumSamples();

    // Coefficients
    // Diffusion gain controlled by Attack knob
    float diffGain = diffusion; 
    float decayGain = decay;
    float dampCoef = damping * 0.4f; // Slower damping filter
    
    for (int n = 0; n < numSamples; ++n)
    {
        float inputL = L[n];
        float inputR = (R) ? R[n] : inputL;
        
        // Sum to mono for diffusion (or keep stereo? Let's sum for density)
        // Scale down input slightly to leave headroom for resonance
        float inMix = (inputL + inputR) * 0.4f;

        // 1. Input Diffusion (Pre-smear)
        // The "Bloom" effect: heavily smear the input before it hits the tank
        float smear = inMix;
        for (int i=0; i<4; ++i)
        {
            // Modulation in pre-diffusers adds the "thickening" / chorus effect
            smear = preDiff[i].process(smear, diffGain, globalDepth * 0.15f, globalRate * 1.2f);
        }
        
        // 2. Tank Process
        // Standard Dattorro/Cloud Tank Logic:
        // Input goes into Delay -> Filter -> Allpasses -> Delay -> ...
        
        // Read from end of delay lines
        float tankOutA = delayA.readAt((int)delayA.buffer.size() - 2); 
        float tankOutB = delayB.readAt((int)delayB.buffer.size() - 2);
        
        // Cross Feedback
        // New Input = Smear + (TankOut * Decay)
        float feedA = smear + (tankOutB * decayGain);
        float feedB = smear + (tankOutA * decayGain);
        
        // Apply Damping (LPF)
        lpfA += dampCoef * (feedA - lpfA);
        lpfB += dampCoef * (feedB - lpfB);
        feedA = lpfA;
        feedB = lpfB;
        
        // Process Allpass Chain A
        float tempA = feedA;
        for(int i=0; i<4; ++i) tempA = apA[i].process(tempA, 0.5f, globalDepth, globalRate * (1.0f + i*0.2f));
        
        // Process Allpass Chain B
        float tempB = feedB;
        for(int i=0; i<4; ++i) tempB = apB[i].process(tempB, 0.5f, globalDepth, globalRate * (1.1f + i*0.22f));
        
        // Soft Clip before writing back to delay to prevent explosion
        tempA = softClip(tempA);
        tempB = softClip(tempB);
        
        // Write to delays
        delayA.write(tempA);
        delayB.write(tempB);
        
        // 3. Taps / Output
        // For simple bloom, we just output the tank taps.
        // Tap different points for stereo width
        float outL = delayA.readAt(256) - delayA.readAt(2000) + delayB.readAt(1500) - delayA.readAt(4000);
        float outR = delayB.readAt(333) - delayB.readAt(2300) + delayA.readAt(1700) - delayB.readAt(4200);
        
        // Final Mix (controlled by external parameters, but we scale by bloom here)
        // High bloom = more wet
        L[n] = outL * 0.4f; // Scale down
        if (R) R[n] = outR * 0.4f;
    }
}
