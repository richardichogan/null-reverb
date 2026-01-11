/*
  ==============================================================================
    ModalBank.h
    Modal resonator bank with slow LFO modulation for organic body
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Utilities.h"

class ModalBank
{
public:
    void prepare(double sampleRate, int samplesPerBlock)
    {
        (void)samplesPerBlock;
        fs = sampleRate;
        
        // Low-mid modal frequencies for dark ambient body
        freqs = { 120.0f, 180.0f, 260.0f, 340.0f, 420.0f, 510.0f };
        filters.clear();
        filters.resize(freqs.size());
        
        lfos.clear();
        lfos.resize(freqs.size());
        
        for (auto& f : filters) 
            f.reset();
            
        for (size_t i = 0; i < lfos.size(); ++i)
        {
            lfos[i].initialise([](float x) { return std::sin(x); }, 128);
            lfos[i].setFrequency(0.01f + i * 0.005f); // Glacial rates
        }
    }

    void setParams(float body, float drift, float damp)
    {
        baseR = MacroMap::modalR(damp);
        lfoDepth = MacroMap::modalLfo(drift);
        bodyGain = juce::jmap(body, 0.0f, 1.0f, 0.0f, 1.5f);
    }

    void process(juce::AudioBuffer<float>& audio);

private:
    double fs = 48000.0;
    std::vector<float> freqs;
    std::vector<juce::dsp::IIR::Filter<float>> filters;
    std::vector<juce::dsp::Oscillator<float>> lfos;
    float baseR = 0.985f, lfoDepth = 0.01f, bodyGain = 0.5f;
};
