/*
  ==============================================================================
    PluginEditor.cpp
    Null Reverb - "Event Horizon" Interface
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

//==============================================================================
// Minimal "Null" Look - Vector Knobs Implementation
//==============================================================================

NullReverbAudioProcessorEditor::NullLookAndFeel::NullLookAndFeel()
{
}

void NullReverbAudioProcessorEditor::NullLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos, float rotaryStartAngle, float rotaryEndAngle, juce::Slider& slider)
{
    // 1. Calculate Geometry
    auto radius = (float) juce::jmin (width, height) * 0.5f - 10.0f;
    auto centreX = (float) x + (float) width  * 0.5f;
    auto centreY = (float) y + (float) height * 0.5f;
    auto rx = centreX - radius;
    auto ry = centreY - radius;
    auto rw = radius * 2.0f;
    
    juce::ignoreUnused(slider, sliderPos, rotaryStartAngle, rotaryEndAngle);
    
    // 2. "Dark Metal" Body
    const float farCoordinate = std::max(centreX + radius, centreY + radius);
    juce::ColourGradient grad(juce::Colours::darkgrey.brighter(0.2f), centreX, centreY, 
                             juce::Colours::black, farCoordinate, 
                             farCoordinate, true);
    g.setGradientFill(grad);
    g.fillEllipse(rx, ry, rw, rw);
    
    // 3. Inner indent (adds depth)
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawEllipse(rx, ry, rw, rw, 2.0f);
    
    // 4. Pointer / Indicator
    juce::Path p;
    auto pointerLength = radius * 0.8f;
    auto pointerThickness = 4.0f;
    p.addRectangle(-pointerThickness * 0.5f, -radius, pointerThickness, pointerLength);
    
    // Rotate
    auto currentAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
    p.applyTransform(juce::AffineTransform::rotation(currentAngle).translated(centreX, centreY));
    
    // Draw Pointer
    g.setColour(juce::Colours::white.withAlpha(0.95f));
    g.fillPath(p);
}

//==============================================================================
NullReverbAudioProcessorEditor::NullReverbAudioProcessorEditor(NullReverbAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p),
      registrationOverlay(licenseManager, [this]() { 
          registrationOverlay.setVisible(false); 
          repaint(); 
      })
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
        s.onValueChange = [this] { repaint(); }; // Repaint parent when slider changes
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
    
    // Start timer for smooth animation updates
    startTimer(30); // ~33fps for smooth arc updates

    regenerateNebula();
}

NullReverbAudioProcessorEditor::~NullReverbAudioProcessorEditor()
{
    setLookAndFeel(nullptr);
}

void NullReverbAudioProcessorEditor::regenerateNebula()
{
    nebulaBlobs.clear();
    constexpr int blobCount = 36;
    for (int i = 0; i < blobCount; ++i)
    {
        NebulaBlob blob;
        blob.angle = random.nextFloat() * juce::MathConstants<float>::twoPi;
    blob.distance = 18.0f + random.nextFloat() * 70.0f;
    blob.radius = 28.0f + random.nextFloat() * 65.0f;
        blob.speed = 0.1f + random.nextFloat() * 0.5f;
        blob.hue = 0.5f + random.nextFloat() * 0.28f; // teal through magenta range
        blob.flickerPhase = random.nextFloat() * juce::MathConstants<float>::twoPi;
        nebulaBlobs.push_back(blob);
    }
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
    
    // 3. Audio-Reactive Nebula behind VOID knob
    auto voidBounds = voidSlider.getBounds();
    const float voidCentreX = static_cast<float>(voidBounds.getCentreX());
    const float voidCentreY = static_cast<float>(voidBounds.getCentreY());
    const float voidRadius  = static_cast<float>(voidBounds.getWidth()) * 0.5f;

    const float audioLevel = displayedLevel;
    const float breathing  = 1.0f + 0.08f * std::sin(animationTime * 0.5f);
    const float nebulaRadius = voidRadius * (0.85f + audioLevel * 1.05f) * breathing;

    auto innerColour = juce::Colour::fromHSV(0.56f + 0.02f * std::sin(animationTime * 0.25f),
                                             0.25f + audioLevel * 0.4f,
                                             0.95f,
                                             0.25f + audioLevel * 0.4f);
    auto outerColour = juce::Colour::fromHSV(innerColour.getHue() + 0.05f,
                                             0.9f,
                                             0.1f,
                                             0.0f);
    juce::ColourGradient baseGlow(innerColour, voidCentreX, voidCentreY,
                                  outerColour, voidCentreX, voidCentreY + nebulaRadius, true);
    g.setGradientFill(baseGlow);
    g.fillEllipse(voidCentreX - nebulaRadius,
                  voidCentreY - nebulaRadius,
                  nebulaRadius * 2.0f,
                  nebulaRadius * 2.0f);

    struct ControlColour { juce::Slider* slider; juce::Colour colour; };
    const std::array<ControlColour, 4> controlColours = {{
        { &driftSlider,  juce::Colour::fromRGB( 64, 196, 255) }, // teal drift
        { &attackSlider, juce::Colour::fromRGB(173, 120, 255) }, // violet attack
        { &mixSlider,    juce::Colour::fromRGB(255, 120, 198) }, // magenta mix
        { &dampSlider,   juce::Colour::fromRGB(118, 255, 214) }  // aqua damp
    }};

    auto sliderNorm = [](juce::Slider* s)
    {
        const double range = s->getMaximum() - s->getMinimum();
        if (range == 0.0)
            return 0.0f;
        return static_cast<float>((s->getValue() - s->getMinimum()) / range);
    };

    auto controlTint = [&](float phase)
    {
        juce::Colour tint = juce::Colours::transparentBlack;
        float totalWeight = 0.0f;

        for (const auto& entry : controlColours)
        {
            const float norm = sliderNorm(entry.slider);
            float weight = (0.25f + norm * 0.9f) * (0.7f + 0.3f * std::sin(phase + norm * juce::MathConstants<float>::twoPi));
            weight *= 0.8f + 0.4f * audioLevel;

            if (totalWeight <= 0.0f)
            {
                tint = entry.colour;
            }
            else
            {
                const float mix = std::max(0.0f, std::min(1.0f, weight / (totalWeight + weight + 1.0e-5f)));
                tint = tint.interpolatedWith(entry.colour, mix);
            }

            totalWeight += weight;
        }

        return tint.withAlpha(1.0f);
    };

    const float colourDensity = std::max(0.25f, std::min(1.5f, 0.35f + audioLevel * 1.2f));

    for (const auto& blob : nebulaBlobs)
    {
        const float baseAngle = blob.angle;
        const float swirl     = std::sin(animationTime * (0.24f + blob.speed * 0.32f) + blob.flickerPhase);
        const float shear     = std::cos(animationTime * (0.16f + blob.speed * 0.22f) + blob.flickerPhase * 0.65f);
        const float pulse     = 0.55f + audioLevel * 0.85f + swirl * 0.28f;

        float organicDistance = blob.distance * (0.55f + 0.25f * swirl + audioLevel * 0.3f);
        float wobbleX = shear * (14.0f + blob.radius * 0.12f);
        float wobbleY = swirl * (12.0f + blob.radius * 0.1f);

        float x = voidCentreX + std::cos(baseAngle) * organicDistance + wobbleX;
        float y = voidCentreY + std::sin(baseAngle) * (organicDistance * 0.7f) + wobbleY;
        float radius = blob.radius * (0.45f + pulse * 0.75f);

        float alpha = 0.04f + audioLevel * 0.3f + swirl * 0.07f;
        alpha = std::max(0.02f, std::min(0.36f, alpha));

        const juce::Colour paletteColour = controlTint(blob.flickerPhase + organicDistance * 0.01f);
        juce::Colour coolTone = juce::Colour::fromHSV(blob.hue, 0.35f, 0.9f, alpha * 0.7f).interpolatedWith(paletteColour, 0.35f);
        juce::Colour warmTone = paletteColour.withAlpha(alpha * 0.5f);
        juce::Colour highlight = paletteColour.brighter(0.45f).withAlpha(std::max(0.04f, std::min(0.65f, alpha * 1.6f)));

        for (int layer = 0; layer < 3; ++layer)
        {
            const float layerScale = 1.0f + layer * 0.4f;
            float layerAlpha = alpha * (0.35f - layer * 0.08f); // Reduced alpha for softness
            if (layerAlpha <= 0.005f)
                continue;

            // Geometry is significantly larger than the gradient to avoid hard edges
            const float gradientRadius = radius * 1.5f * layerScale;
            const float geometryRadius = gradientRadius * 1.5f; 

            juce::ColourGradient haloGradient(coolTone.withAlpha(layerAlpha * 0.6f), x, y,
                                              warmTone.withAlpha(0.0f),
                                              x + gradientRadius,
                                              y + gradientRadius,
                                              true);
            haloGradient.addColour(0.2f, warmTone.withAlpha(layerAlpha * (0.5f + 0.2f * audioLevel)));
            haloGradient.addColour(0.6f, coolTone.withAlpha(layerAlpha * 0.08f));
            haloGradient.addColour(1.0f, juce::Colours::transparentBlack); // Ensure explicit fade to zero
            g.setGradientFill(haloGradient);

            g.fillEllipse(x - geometryRadius,
                          y - geometryRadius * 0.9f,
                          geometryRadius * 2.0f,
                          geometryRadius * 1.8f);
        }

        // Soft body gradient (Cloud-like)
        const float bodyRad = radius * 1.2f;
        juce::ColourGradient bodyGradient(paletteColour.withAlpha(alpha * 0.5f), x, y,
                                          paletteColour.withAlpha(0.0f), x + bodyRad * 1.2f, y + bodyRad * 1.2f, true);
        bodyGradient.addColour(0.4f, highlight.withAlpha(highlight.getFloatAlpha() * (0.4f + audioLevel * 0.3f)));
        bodyGradient.addColour(1.0f, juce::Colours::transparentBlack);
        g.setGradientFill(bodyGradient);
        
        // Draw body geometry larger than gradient
        g.fillEllipse(x - bodyRad * 1.5f,
                      y - bodyRad * 1.3f,
                      bodyRad * 3.0f,
                      bodyRad * 2.6f);

        // Removed the solid core ellipse to eliminate the "hard dot" in the center.
        // Instead, add a very faint highlight glow if needed, but keeping it diaphanous.

        const int wispCount = static_cast<int>(4 + colourDensity * 6.0f);
        for (int w = 0; w < wispCount; ++w)
        {
            float wPhase = blob.flickerPhase + w * 1.19f;
            float orbit = radius * (0.12f + 0.45f * std::sin(animationTime * 0.7f + wPhase));
            float wX = x + std::cos(wPhase) * orbit + shear * 8.0f;
            float wY = y + std::sin(wPhase * 0.55f) * orbit * 0.8f + swirl * 6.0f;
            // Larger wisp size for softer edges
            float wSize = radius * (0.25f + 0.2f * colourDensity) * (0.65f + 0.35f * std::sin(animationTime * 0.95f + wPhase));

            juce::Colour wColour = controlTint(wPhase * 0.3f + baseAngle).withAlpha(0.02f + 0.05f * colourDensity);
            
            // Use a gradient for wisps too instead of solid fill
            juce::ColourGradient wispGrad(wColour, wX, wY, wColour.withAlpha(0.0f), wX + wSize, wY + wSize, true);
            g.setGradientFill(wispGrad);
            g.fillEllipse(wX - wSize, wY - wSize * 0.8f, wSize * 2.0f, wSize * 1.6f);
        }
    }

    // Soft highlight overlay to emulate gas wisps
    juce::ColourGradient veilGradient(juce::Colour::fromRGBA(30, 50, 90, 120).withAlpha(0.08f + audioLevel * 0.12f),
                                      voidCentreX, voidCentreY - nebulaRadius * 0.4f,
                                      juce::Colour::fromRGBA(90, 30, 80, 80).withAlpha(0.02f + audioLevel * 0.04f),
                                      voidCentreX, voidCentreY + nebulaRadius * 0.8f, true);
    veilGradient.addColour(0.35, juce::Colour::fromRGBA(180, 120, 255, 90).withAlpha(0.04f + audioLevel * 0.05f));
    g.setGradientFill(veilGradient);
    g.fillEllipse(voidCentreX - nebulaRadius * 0.75f,
                  voidCentreY - nebulaRadius * 0.55f,
                  nebulaRadius * 1.5f,
                  nebulaRadius * 1.15f);
    
    // 4. Draw Neon Arcs (BEFORE sliders, so they appear behind)
    auto drawArc = [&](juce::Slider& slider) {
        auto bounds = slider.getBounds();
        auto centreX = bounds.getCentreX();
        auto centreY = bounds.getCentreY();
        auto radius = bounds.getWidth() / 2.0f - 10.0f;
        auto arcRadius = radius + 12.0f;
        
        float rotaryStartAngle = juce::MathConstants<float>::pi * 1.2f;
        float rotaryEndAngle = juce::MathConstants<float>::pi * 2.8f;
        float sliderPos = (slider.getValue() - slider.getMinimum()) / (slider.getMaximum() - slider.getMinimum());
        auto currentAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        
        auto arcStroke = 3.0f;
        auto neonBlue = juce::Colour(0xff00d4ff);
        
        // Background arc
        juce::Path backgroundArc;
        backgroundArc.addCentredArc(centreX, centreY, arcRadius, arcRadius, 0.0f, 
                                   rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xff1a3a52).withAlpha(0.3f));
        g.strokePath(backgroundArc, juce::PathStrokeType(arcStroke));
        
        // Value arc with glow
        juce::Path valueArc;
        valueArc.addCentredArc(centreX, centreY, arcRadius, arcRadius, 0.0f, 
                              rotaryStartAngle, currentAngle, true);
        
        g.setColour(neonBlue.withAlpha(0.15f));
        g.strokePath(valueArc, juce::PathStrokeType(arcStroke + 6.0f));
        g.setColour(neonBlue.withAlpha(0.3f));
        g.strokePath(valueArc, juce::PathStrokeType(arcStroke + 3.0f));
        g.setColour(neonBlue.withAlpha(0.9f));
        g.strokePath(valueArc, juce::PathStrokeType(arcStroke));
    };
    
    // Draw arcs for all sliders
    drawArc(voidSlider);
    drawArc(driftSlider);
    drawArc(attackSlider);
    drawArc(mixSlider);
    drawArc(dampSlider);
    
    // 4. Parameter Labels (drawn below knobs)
    g.setFont(14.0f);
    g.setColour(juce::Colours::grey.brighter(0.5f));
    
    auto drawLabel = [&](juce::String text, juce::Rectangle<int> knobBounds) {
        auto labelArea = knobBounds.withY(knobBounds.getBottom() + 5).withHeight(20);
        g.drawText(text.toUpperCase(), labelArea, juce::Justification::centred, false);
    };
    
    drawLabel("Drift", driftSlider.getBounds());
    drawLabel("Attack", attackSlider.getBounds());
    drawLabel("Void", voidSlider.getBounds());
    drawLabel("Mix", mixSlider.getBounds());
    drawLabel("Damp", dampSlider.getBounds());
    
    // 5. Version
    g.setFont(10.0f);
    g.setColour(juce::Colours::white.withAlpha(0.2f));
    g.drawText("v1.13.08", getLocalBounds().removeFromBottom(20), juce::Justification::bottomRight, false);
}

void NullReverbAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds().reduced(20);
    bounds.removeFromTop(50); // Header
    
    // Central large VOID knob
    int centerKnobSize = 200;
    auto centerArea = bounds.withSizeKeepingCentre(centerKnobSize, centerKnobSize);
    voidSlider.setBounds(centerArea);
    
    // Corner knobs - smaller size
    int cornerKnobSize = 80;
    int margin = 30;
    
    // Top-left: DRIFT
    driftSlider.setBounds(margin, bounds.getY() + margin, cornerKnobSize, cornerKnobSize);
    
    // Top-right: ATTACK
    attackSlider.setBounds(getWidth() - margin - cornerKnobSize, bounds.getY() + margin, cornerKnobSize, cornerKnobSize);
    
    // Bottom-left: MIX
    mixSlider.setBounds(margin, getHeight() - margin - cornerKnobSize - 40, cornerKnobSize, cornerKnobSize);
    
    // Bottom-right: DAMP
    dampSlider.setBounds(getWidth() - margin - cornerKnobSize, getHeight() - margin - cornerKnobSize - 40, cornerKnobSize, cornerKnobSize);
    
    if (registrationOverlay.isVisible())
        registrationOverlay.setBounds(getLocalBounds());
}

void NullReverbAudioProcessorEditor::timerCallback()
{
    animationTime += 0.05f; // Increment animation time

    const float target = audioProcessor.currentAmplitude.load();
    const float smoothing = 0.12f; // responsiveness
    displayedLevel = (1.0f - smoothing) * displayedLevel + smoothing * target;

    repaint(); // Continuously repaint to update arcs and animation smoothly
}

//==============================================================================
// RegistrationOverlay Implementation
//==============================================================================
NullReverbAudioProcessorEditor::RegistrationOverlay::RegistrationOverlay(LicenseManager& lm, std::function<void()> onRegistered)
    : licenseManager(lm), onRegisteredCallback(onRegistered)
{
    // Title
    titleLabel.setText("REGISTRATION REQUIRED", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(28.0f, juce::Font::bold));
    titleLabel.setJustificationType(juce::Justification::centred);
    titleLabel.setColour(juce::Label::textColourId, juce::Colour(0xffc5b358)); // Gold
    addAndMakeVisible(titleLabel);
    
    // Instructions
    instructionLabel.setText("Please enter your email and license key to unlock Null Reverb.", juce::dontSendNotification);
    instructionLabel.setFont(juce::Font(15.0f, juce::Font::plain));
    instructionLabel.setJustificationType(juce::Justification::centred);
    instructionLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe0e0e0));
    addAndMakeVisible(instructionLabel);
    
    // Email Input
    emailLabel.setText("Email Address", juce::dontSendNotification);
    emailLabel.setFont(juce::Font(12.0f, juce::Font::bold));
    emailLabel.setJustificationType(juce::Justification::centred);
    emailLabel.setColour(juce::Label::textColourId, juce::Colour(0xff808080));
    addAndMakeVisible(emailLabel);
    
    emailEditor.setJustification(juce::Justification::centred);
    emailEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0f0f0f));
    emailEditor.setColour(juce::TextEditor::textColourId, juce::Colour(0xffffffff));
    emailEditor.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff3a3a3a));
    emailEditor.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0xffc5b358)); // Gold
    addAndMakeVisible(emailEditor);
    
    // Key Input
    keyLabel.setText("License Key", juce::dontSendNotification);
    keyLabel.setFont(juce::Font(12.0f, juce::Font::bold));
    keyLabel.setJustificationType(juce::Justification::centred);
    keyLabel.setColour(juce::Label::textColourId, juce::Colour(0xff808080));
    addAndMakeVisible(keyLabel);
    
    keyEditor.setJustification(juce::Justification::centred);
    keyEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0f0f0f));
    keyEditor.setColour(juce::TextEditor::textColourId, juce::Colour(0xffffffff));
    keyEditor.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff3a3a3a));
    keyEditor.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0xffc5b358)); // Gold
    addAndMakeVisible(keyEditor);
    
    // Status
    statusLabel.setText("", juce::dontSendNotification);
    statusLabel.setJustificationType(juce::Justification::centred);
    statusLabel.setFont(juce::Font(14.0f, juce::Font::bold));
    statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xffff4444));
    addAndMakeVisible(statusLabel);
    
    // Register Button
    registerButton.setButtonText("UNLOCK PLUGIN");
    registerButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xffc5b358)); // Gold
    registerButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xff050505)); // Black Text
    registerButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffd4c46a)); // Lighter Gold
    registerButton.onClick = [this]() { checkLicense(); };
    addAndMakeVisible(registerButton);
    
    // Get License Button (Styled as link)
    getLicenseButton.setButtonText("Get Free License");
    getLicenseButton.setColour(juce::TextButton::buttonColourId, juce::Colours::transparentBlack);
    getLicenseButton.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffc5b358)); // Gold
    getLicenseButton.setColour(juce::TextButton::textColourOnId, juce::Colour(0xffe0d070)); // Lighter Gold
    getLicenseButton.onClick = []() { juce::URL("https://nullinvocation.themicrosoftcloudblog.com/register").launchInDefaultBrowser(); };
    addAndMakeVisible(getLicenseButton);
}

void NullReverbAudioProcessorEditor::RegistrationOverlay::checkLicense()
{
    auto email = emailEditor.getText();
    auto key = keyEditor.getText();
    
    if (email.isEmpty() || key.isEmpty())
    {
        statusLabel.setText("Please fill in all fields", juce::dontSendNotification);
        return;
    }
    
    if (licenseManager.registerProduct(email, key))
    {
        statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xff44ff44));
        statusLabel.setText("Registration Successful!", juce::dontSendNotification);
        
        // Delay slightly to show success message
        juce::Timer::callAfterDelay(1000, [this]() {
            if (onRegisteredCallback)
                onRegisteredCallback();
        });
    }
    else
    {
        statusLabel.setColour(juce::Label::textColourId, juce::Colour(0xffff4444));
        statusLabel.setText("Invalid Email or Key", juce::dontSendNotification);
    }
}

void NullReverbAudioProcessorEditor::RegistrationOverlay::paint(juce::Graphics& g)
{
    // Semi-transparent background to block UI
    g.fillAll(juce::Colour(0xee000000));
    
    // Dialog box - make it slightly larger
    auto bounds = getLocalBounds().toFloat().reduced(60, 30);
    
    // Drop shadow
    juce::DropShadow shadow(juce::Colours::black.withAlpha(0.8f), 20, {0, 10});
    shadow.drawForRectangle(g, bounds.toNearestInt());
    
    // Background gradient - Darker, more industrial
    g.setGradientFill(juce::ColourGradient(
        juce::Colour(0xff151515), bounds.getCentreX(), bounds.getY(),
        juce::Colour(0xff050505), bounds.getCentreX(), bounds.getBottom(),
        false));
    g.fillRoundedRectangle(bounds, 8.0f); // Sharper corners
    
    // Border - Gold/Bronze accent
    g.setColour(juce::Colour(0xffc5b358).withAlpha(0.3f));
    g.drawRoundedRectangle(bounds, 8.0f, 1.0f);
    
    // Inner highlight
    g.setColour(juce::Colour(0xffffffff).withAlpha(0.03f));
    g.drawRoundedRectangle(bounds.reduced(1), 8.0f, 1.0f);
}

void NullReverbAudioProcessorEditor::RegistrationOverlay::resized()
{
    // Match the bounds in paint()
    auto bounds = getLocalBounds().reduced(60, 30);
    auto area = bounds.reduced(30, 20);
    
    // Title
    titleLabel.setBounds(area.removeFromTop(35));
    
    // Instructions
    instructionLabel.setBounds(area.removeFromTop(25));
    
    area.removeFromTop(15); // Spacer
    
    // Email
    emailLabel.setBounds(area.removeFromTop(20));
    emailEditor.setBounds(area.removeFromTop(30).withSizeKeepingCentre(320, 30));
    
    area.removeFromTop(10); // Spacer
    
    // Key
    keyLabel.setBounds(area.removeFromTop(20));
    keyEditor.setBounds(area.removeFromTop(30).withSizeKeepingCentre(320, 30));
    
    area.removeFromTop(15); // Spacer
    
    // Status
    statusLabel.setBounds(area.removeFromTop(25));
    
    // Buttons
    auto buttonArea = area.removeFromTop(40);
    registerButton.setBounds(buttonArea.withSizeKeepingCentre(160, 35));
    
    getLicenseButton.setBounds(area.removeFromBottom(30).withSizeKeepingCentre(140, 25));
}
