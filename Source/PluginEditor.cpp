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
// Minimal "Null" Look - Vector Knobs Implementation
//==============================================================================

NullReverbAudioProcessorEditor::NullLookAndFeel::NullLookAndFeel()
{
}

void NullReverbAudioProcessorEditor::NullLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider)
{
    // 1. Calculate Geometry
    // Ensure we strictly stay within bounds and don't draw any bounding boxes
    auto radius = (float) juce::jmin (width / 2, height / 2) - 10.0f; // Padding to be safe
    auto centreX = (float) x + (float) width  * 0.5f;
    auto centreY = (float) y + (float) height * 0.5f;
    auto rx = centreX - radius;
    auto ry = centreY - radius;
    auto rw = radius * 2.0f;
    
    // 2. "Dark Metal" Body
    // Radial gradient from bright-ish grey to black for metallic look
    juce::ColourGradient grad(juce::Colours::darkgrey.brighter(0.2f), centreX, centreY, 
                             juce::Colours::black, juce::jmax(centreX + radius, centreY + radius), 
                             juce::jmax(centreY + radius, centreY + radius), true);
    
    juce::ignoreUnused(slider);
    g.setGradientFill(grad);
    g.fillEllipse(rx, ry, rw, rw);
    
    // 3. Inner indent (optional, adds depth)
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawEllipse(rx, ry, rw, rw, 2.0f);
    
    // 4. Pointer / Indicator
    // Vector rectangle pointer
    juce::Path p;
    auto pointerLength = radius * 0.8f;
    auto pointerThickness = 4.0f;
    p.addRectangle(-pointerThickness * 0.5f, -radius, pointerThickness, pointerLength);
    
    // Rotate
    auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    p.applyTransform(juce::AffineTransform::rotation(angle).translated(centreX, centreY));
    
    // Draw Pointer
    g.setColour(juce::Colours::white.darker(0.1f));
    g.fillPath(p);
}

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
    // 1. Dark Background
    g.fillAll(juce::Colour(0xff1a1a1a)); // Dark grey background
    
    if (imgBackground.isValid())
         g.drawImage(imgBackground, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    
    // 2. Main Title
    g.setColour(juce::Colours::white.withAlpha(0.9f));
    g.setFont(24.0f);
    g.drawText("NULL REVERB", getLocalBounds().removeFromTop(50), juce::Justification::centred, false);
    
    // 3. Parameter Labels
    g.setFont(14.0f);
    g.setColour(juce::Colours::grey.brighter(0.5f));
    
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(50); // Skip header
    int w = area.getWidth() / 5;
    
    // Helper to draw label centered over slider column
    auto drawLabel = [&](juce::String text, int index) {
        auto r = area;
        r.setWidth(w);
        r.setX(area.getX() + index * w);
        r.setHeight(20); // Label height
        g.drawText(text.toUpperCase(), r, juce::Justification::centred, false);
    };
    
    drawLabel("Void", 0);
    drawLabel("Drift", 1);
    drawLabel("Attack", 2);
    drawLabel("Mix", 3);
    drawLabel("Damp", 4);
    
    // 4. Version
    g.setFont(10.0f);
    g.setColour(juce::Colours::white.withAlpha(0.2f));
    g.drawText("v1.13.01", getLocalBounds().removeFromBottom(20), juce::Justification::bottomRight, false);
}

void NullReverbAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(20);
    area.removeFromTop(50); // Header
    area.removeFromTop(30); // Labels space
    
    int w = area.getWidth() / 5;
    
    voidSlider.setBounds(area.removeFromLeft(w).reduced(5));
    driftSlider.setBounds(area.removeFromLeft(w).reduced(5));
    attackSlider.setBounds(area.removeFromLeft(w).reduced(5));
    mixSlider.setBounds(area.removeFromLeft(w).reduced(5));
    dampSlider.setBounds(area.removeFromLeft(w).reduced(5));
    
    if (registrationOverlay.isVisible())
        registrationOverlay.setBounds(getLocalBounds());
}

void NullReverbAudioProcessorEditor::timerCallback()
{
}
