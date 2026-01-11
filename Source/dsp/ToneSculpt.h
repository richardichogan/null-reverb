/*
  ==============================================================================
    ToneSculpt.h
    Pre/post tonal shaping with low-mid tilt and high-frequency damping
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>

class ToneSculpt
{
public:
    void prepare(double sampleRate, int samplesPerBlock) 
    { 
        (void)samplesPerBlock;
        fs = sampleRate; 
        fLS.reset();
        fHS.reset();
    }
    
    void setParams(float darkness, float body)
    {
        lowShelfGain = juce::jmap(body, 0.0f, 1.0f, 0.0f, 2.0f);    // Reduced boost
        highCutGain  = juce::jmap(darkness, 0.0f, 1.0f, 0.0f, -6.0f); // Reduced cut
        
        ls = juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            fs, 320.0, 0.707f, juce::Decibels::decibelsToGain(lowShelfGain));
        hs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            fs, 3000.0, 0.707f, juce::Decibels::decibelsToGain(highCutGain));
        
        fLS.coefficients = ls; 
        fHS.coefficients = hs;
    }

    void pre(juce::AudioBuffer<float>& audio)
    {
        juce::dsp::AudioBlock<float> block(audio);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        fLS.process(ctx);
    }

    void post(juce::AudioBuffer<float>& audio)
    {
        juce::dsp::AudioBlock<float> block(audio);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        fHS.process(ctx);
    }

private:
    double fs = 48000.0;
    float lowShelfGain = 0.0f, highCutGain = 0.0f;
    juce::dsp::IIR::Coefficients<float>::Ptr ls, hs;
    juce::dsp::IIR::Filter<float> fLS, fHS;
};
