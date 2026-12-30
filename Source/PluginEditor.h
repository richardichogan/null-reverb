/*
  ==============================================================================
    PluginEditor.h
    Null Reverb - "Event Horizon" Interface
  ==============================================================================
*/

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>
#include "PluginProcessor.h"

class NullReverbAudioProcessorEditor : public juce::AudioProcessorEditor, public juce::Timer
{
public:
    NullReverbAudioProcessorEditor(NullReverbAudioProcessor&);
    ~NullReverbAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    NullReverbAudioProcessor& audioProcessor;
    
    // Minimal "Null" Look
    class NullLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        NullLookAndFeel();
        void drawRotarySlider(juce::Graphics&, int x, int y, int width, int height,
                              float sliderPosProportional, float rotaryStartAngle, float rotaryEndAngle,
                              juce::Slider&) override;
    };
    
    NullLookAndFeel nullLookAndFeel;
    juce::Image imgBackground; // Background image
    
    // Animation state
    float animationTime = 0.0f;
    float displayedLevel = 0.0f;
    juce::Random random;

    struct NebulaBlob
    {
        float angle;
        float distance;
        float radius;
        float speed;
        float hue;
        float flickerPhase;
    };
    std::vector<NebulaBlob> nebulaBlobs;
    void regenerateNebula();
    
    // Active Parameters
    juce::Slider voidSlider;   // Was Bloom
    juce::Slider driftSlider;
    juce::Slider attackSlider; // Was Darkness
    juce::Slider mixSlider;
    juce::Slider dampSlider;
    
    // Attachments
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> voidAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driftAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> dampAttachment;
    
    // Internal Helper
    void configureSlider(juce::Slider& slider, const juce::String& paramId, std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NullReverbAudioProcessorEditor)
};
