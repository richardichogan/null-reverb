/*
  ==============================================================================
    ModalBank.cpp
    Modal resonator processing with LFO modulation
  ==============================================================================
*/

#include "ModalBank.h"

void ModalBank::process(juce::AudioBuffer<float>& audio)
{
    juce::dsp::AudioBlock<float> block(audio);
    
    for (size_t i = 0; i < filters.size(); ++i)
    {
        // Slow LFO modulation of modal frequency
        const float lfoOut = lfos[i].processSample(0.0f) * lfoDepth;
        const float fMod = freqs[i] * (1.0f + lfoOut);
        
        // Create peak filter at modulated frequency
        filters[i].coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            fs, 
            fMod, 
            0.8f,  // Q factor
            juce::Decibels::decibelsToGain(bodyGain * 3.0f)
        );
        
        // Process through modal filter
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        filters[i].process(ctx);
    }
}
