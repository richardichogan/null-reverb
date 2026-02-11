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
#include "LicenseManager.h"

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
    LicenseManager licenseManager;
    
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
    
    // Registration Overlay
    class RegistrationOverlay : public juce::Component
    {
    public:
        RegistrationOverlay(LicenseManager& lm, std::function<void()> onRegistered);
        void paint(juce::Graphics& g) override;
        void resized() override;
        
    private:
        LicenseManager& licenseManager;
        std::function<void()> onRegisteredCallback;
        
        juce::Label titleLabel;
        juce::Label instructionLabel;
        juce::Label emailLabel;
        juce::TextEditor emailEditor;
        juce::Label keyLabel;
        juce::TextEditor keyEditor;
        juce::Label statusLabel;
        
        juce::TextButton registerButton;
        juce::TextButton getLicenseButton;
        
        void checkLicense();
    };
    
    RegistrationOverlay registrationOverlay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NullReverbAudioProcessorEditor)
};
