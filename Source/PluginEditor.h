/*
  ==============================================================================
    PluginEditor.h
    Null Reverb - "Event Horizon" Interface
  ==============================================================================
*/

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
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
    
    // Registration Overlay (kept minimal)
    class RegistrationOverlay : public juce::Component
    {
    public:
        RegistrationOverlay(LicenseManager& lm, std::function<void()> onRegister)
           : licenseManager(lm), onRegisterCallback(onRegister) 
        {
             registerButton.setButtonText("Unlock Mode");
             registerButton.onClick = [this] { 
                 // Auto-unlock for simplicity in this dev phase
                 juce::String email = "dev@null.com";
                 juce::String key = LicenseManager::generateKeyForEmail(email);
                 licenseManager.registerProduct(email, key); 
                 if(onRegisterCallback) onRegisterCallback();
             };
             addAndMakeVisible(registerButton);
        }
        
        void paint(juce::Graphics& g) override {
            g.fillAll(juce::Colours::black.withAlpha(0.85f));
            g.setColour(juce::Colours::white);
            g.setFont(16.0f);
            g.drawText("NULL REVERB - UNLOCKED", getLocalBounds().removeFromTop(100), juce::Justification::centred, true);
        }
        
        void resized() override {
            auto area = getLocalBounds().getCentre().toInt();
            registerButton.setBounds(area.x - 60, area.y, 120, 24);
        }
        
    private:
        LicenseManager& licenseManager;
        std::function<void()> onRegisterCallback;
        juce::TextButton registerButton;
    };
    
    RegistrationOverlay registrationOverlay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NullReverbAudioProcessorEditor)
};
