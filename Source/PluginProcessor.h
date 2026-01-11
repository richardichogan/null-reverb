/*
  ==============================================================================
    PluginProcessor.h
    Null Reverb - Ambient Cloud Engine Audio Processing
  ==============================================================================
*/

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "dsp/SpectralBlur.h"
#include "dsp/GranularEngine.h"
#include "dsp/ModalBank.h"
#include "dsp/StereoBloom.h"
#include "dsp/ToneSculpt.h"
#include "dsp/FreezeBloom.h"

class NullReverbAudioProcessor : public juce::AudioProcessor
{
public:
    NullReverbAudioProcessor();
    ~NullReverbAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Access to parameters
    juce::AudioProcessorValueTreeState& getParameters() { return parameters; }

    std::atomic<float> currentAmplitude { 0.0f };

private:
    // Parameter State
    juce::AudioProcessorValueTreeState parameters;
    
    // Basic state
    float currentSampleRate = 44100.0f;
    
    // DSP Modules - Ambient Cloud Engine
    SpectralBlur spectralBlur;
    GranularEngine granular;
    ModalBank modal;
    StereoBloom stereo;
    ToneSculpt tone;
    FreezeBloom freeze;
    
    // Helper to create parameter layout
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NullReverbAudioProcessor)
};
