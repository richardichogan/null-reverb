/*
  ==============================================================================
    PluginEditor.cpp
    Null Reverb - "Event Horizon" Interface
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

//==============================================================================
// Minimal "Null" Look - RESET
//==============================================================================

NullReverbAudioProcessorEditor::NullLookAndFeel::NullLookAndFeel()
{
    // Basic Colours
    setColour(juce::Slider::rotarySliderFillColourId, juce::Colours::red);
    setColour(juce::Slider::thumbColourId, juce::Colours::white);
}

// Removing custom drawRotarySlider and drawLinearSlider to force default look
// Removing all custom graphics code to start from scratch.

//==============================================================================
NullReverbAudioProcessorEditor::NullReverbAudioProcessorEditor(NullReverbAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p),
      registrationOverlay(licenseManager, [this]() { repaint(); })
{
    // Load Assets (Background kept)
    imgBackground = juce::ImageCache::getFromMemory(BinaryData::backgroundimage_png, BinaryData::backgroundimage_pngSize);

    // Minimal Look
    setLookAndFeel(&nullLookAndFeel);
    
    // Configure Sliders
    auto initSlider = [&](juce::Slider& s, const juce::String& id, std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att)
    {
        configureSlider(s, id, att);
        s.setSliderStyle(juce::Slider::RotaryVerticalDrag); // Standard
        s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    };

    initSlider(voidSlider, "bloom", voidAttachment);
    initSlider(driftSlider, "drift", driftAttachment);
    initSlider(attackSlider, "darkness", attackAttachment);
    initSlider(mixSlider, "mix", mixAttachment);
    initSlider(dampSlider, "damp", dampAttachment);

    // Registration
    addAndMakeVisible(registrationOverlay);
    if (licenseManager.isRegistered())
        registrationOverlay.setVisible(false);
    
    setSize(600, 400);
}

NullReverbAudioProcessorEditor::~NullReverbAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void NullReverbAudioProcessorEditor::configureSlider(juce::Slider& slider, const juce::String& paramId, std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& attachment)
{
    addAndMakeVisible(slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.getParameters(), paramId, slider);
}

//==============================================================================
void NullReverbAudioProcessorEditor::paint(juce::Graphics& g)
{
    // CLEANED PAINT ROUTINE
    g.fillAll(juce::Colours::black);
    
    // 1. Background
    if (imgBackground.isValid())
        g.drawImage(imgBackground, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    
    // 2. Simple Text
    g.setColour(juce::Colours::white);
    g.setFont(20.0f);
    g.drawText("NULL REVERB", getLocalBounds().removeFromTop(40), juce::Justification::centred, false);
    
    // NO VISUALIZER. NO CUSTOM SHAPES.
    
    g.setFont(12.0f);
    g.drawText("v1.13.00 (RESET)", getLocalBounds().removeFromBottom(20), juce::Justification::bottomRight, false);
}

void NullReverbAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(40); // Header
    
    int w = area.getWidth() / 5;
    
    voidSlider.setBounds(area.removeFromLeft(w));
    driftSlider.setBounds(area.removeFromLeft(w));
    attackSlider.setBounds(area.removeFromLeft(w));
    mixSlider.setBounds(area.removeFromLeft(w));
    dampSlider.setBounds(area.removeFromLeft(w));
    
    if (registrationOverlay.isVisible())
        registrationOverlay.setBounds(getLocalBounds());
}

void NullReverbAudioProcessorEditor::timerCallback()
{
}
