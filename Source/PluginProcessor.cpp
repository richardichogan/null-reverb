/*
  ==============================================================================
    PluginProcessor.cpp
    Null Reverb - Ambient Cloud Engine Implementation
  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
NullReverbAudioProcessor::NullReverbAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, juce::Identifier("NullReverb"), createParameterLayout())
{
}

NullReverbAudioProcessor::~NullReverbAudioProcessor()
{
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout NullReverbAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    
    // Ambient Bloom Parameters
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "bloom", "BLOOM", 0.0f, 1.0f, 0.5f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "drift", "DRIFT", 0.0f, 1.0f, 0.3f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "darkness", "DARKNESS", 0.0f, 1.0f, 0.5f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "body", "BODY", 0.0f, 1.0f, 0.4f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "width", "WIDTH", 0.0f, 1.0f, 0.5f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "mix", "MIX", 0.0f, 1.0f, 0.5f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "damp", "DAMP", 0.0f, 1.0f, 0.6f));
    
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "freezeMix", "FREEZE MIX", 0.0f, 1.0f, 0.0f));
    
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "freezeOn", "FREEZE", false));
    
    return { params.begin(), params.end() };
}

//==============================================================================
const juce::String NullReverbAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool NullReverbAudioProcessor::acceptsMidi() const
{
    return false;
}

bool NullReverbAudioProcessor::producesMidi() const
{
    return false;
}

bool NullReverbAudioProcessor::isMidiEffect() const
{
    return false;
}

double NullReverbAudioProcessor::getTailLengthSeconds() const
{
    return 30.0;
}

int NullReverbAudioProcessor::getNumPrograms()
{
    return 1;
}

int NullReverbAudioProcessor::getCurrentProgram()
{
    return 0;
}

void NullReverbAudioProcessor::setCurrentProgram(int index)
{
}

const juce::String NullReverbAudioProcessor::getProgramName(int index)
{
    return {};
}

void NullReverbAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
}

//==============================================================================
void NullReverbAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = static_cast<float>(sampleRate);
    
    // Initialize all DSP modules
    spectralBlur.prepare(sampleRate, samplesPerBlock);
    granular.prepare(sampleRate, samplesPerBlock);
    modal.prepare(sampleRate, samplesPerBlock);
    stereo.prepare(sampleRate, samplesPerBlock);
    tone.prepare(sampleRate, samplesPerBlock);
    freeze.prepare(sampleRate, samplesPerBlock);
}

void NullReverbAudioProcessor::releaseResources()
{
}

bool NullReverbAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
    
    return true;
}

void NullReverbAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());
    
    // Read parameters
    const float bloom     = *parameters.getRawParameterValue("bloom");
    const float drift     = *parameters.getRawParameterValue("drift");
    const float darkness  = *parameters.getRawParameterValue("darkness");
    const float body      = *parameters.getRawParameterValue("body");
    const float width     = *parameters.getRawParameterValue("width");
    const float mix       = *parameters.getRawParameterValue("mix");
    const float damp      = *parameters.getRawParameterValue("damp");
    const float freezeMix = *parameters.getRawParameterValue("freezeMix");
    const bool  freezeOn  = *parameters.getRawParameterValue("freezeOn") > 0.5f;
    
    // Map parameters to DSP modules
    spectralBlur.setParams(bloom, drift, darkness, damp);
    granular.setParams(bloom, drift);
    modal.setParams(body, drift, damp);
    tone.setParams(darkness, body);
    stereo.setParams(width, darkness);
    freeze.setParams(freezeMix, freezeOn, darkness, damp);
    
    // Save dry signal for mixing
    juce::AudioBuffer<float> dry;
    dry.makeCopyOf(buffer);
    
    // Create wet buffer
    juce::AudioBuffer<float> wet;
    wet.makeCopyOf(buffer);
    
    // Process through DSP chain
    // tone.pre(wet);              // Pre-emphasis/tilt
    spectralBlur.process(wet);  // Spectral smearing + dark tilt
    // granular.process(wet);      // Granular texture
    // modal.process(wet);         // Modal resonance body
    // stereo.process(wet);        // Stereo width/decorrelation
    // freeze.process(wet, dry);   // Freeze bed layer
    // tone.post(wet);             // Post-emphasis/damping
    
    // Dry/wet mix
    float currentMax = 0.0f;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        auto* dryPtr = dry.getReadPointer(ch);
        auto* wetPtr = wet.getReadPointer(ch);
        auto* out = buffer.getWritePointer(ch);
        
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float w = wetPtr[i];
            // Amplitude follower for UI
            float absW = std::abs(w);
            if (absW > currentMax) currentMax = absW;

            out[i] = (1.0f - mix) * dryPtr[i] + mix * w;
        }
    }
    
    // Smooth decay for visualizer
    float prev = currentAmplitude.load();
    float target = currentMax;
    // Attack fast, decay slow
    if (target > prev) currentAmplitude.store(target);
    else currentAmplitude.store(prev * 0.95f); // Simple envelope
}

//==============================================================================
bool NullReverbAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* NullReverbAudioProcessor::createEditor()
{
    return new NullReverbAudioProcessorEditor(*this);
}

//==============================================================================
void NullReverbAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void NullReverbAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    
    if (xmlState.get() != nullptr)
        if (xmlState->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xmlState));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NullReverbAudioProcessor();
}
