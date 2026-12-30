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

    // The IDs are the original ones. The names are what Ableton shows.
    const auto add = [&params] (const char* id, const char* name, float start)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name,
            juce::NormalisableRange<float> (0.0f, 1.0f), start, juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; })
                .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue() / 100.0f; })));
    };

    add ("bloom", "Void", 0.45f);
    add ("drift", "Drift", 0.3f);
    add ("darkness", "Attack", 0.2f);
    add ("damp", "Damp", 0.5f);
    add ("width", "Width", 0.5f);
    add ("mix", "Mix", 0.35f);
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freezeOn", 1 }, "Freeze", false));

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
    return 60.0;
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
    
    reverb.prepare (sampleRate, samplesPerBlock);
    dry.setSize (2, samplesPerBlock);

    for (auto* s : { &mixSmooth, &widthSmooth })
        s->reset (sampleRate, 0.03);
    mixSmooth.setCurrentAndTargetValue (*parameters.getRawParameterValue ("mix"));
    widthSmooth.setCurrentAndTargetValue (*parameters.getRawParameterValue ("width"));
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
    
    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const auto value = [this] (const char* id) { return parameters.getRawParameterValue (id)->load(); };

    reverb.setParams (value ("bloom"), value ("drift"), value ("darkness"), value ("damp"));
    reverb.setFreeze (value ("freezeOn") > 0.5f);
    mixSmooth.setTargetValue (value ("mix"));
    widthSmooth.setTargetValue (value ("width"));

    dry.setSize (2, numSamples, false, false, true);
    for (int ch = 0; ch < 2; ++ch)
        dry.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    reverb.process (buffer);

    auto* left = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);
    const auto* dryL = dry.getReadPointer (0);
    const auto* dryR = dry.getReadPointer (1);
    float currentMax = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        // Width: 0 is mono, halfway is natural, 1 is as wide as it goes
        const float mid = 0.5f * (left[i] + right[i]);
        const float side = 0.5f * (left[i] - right[i]) * widthSmooth.getNextValue() * 2.0f;
        const float wetL = mid + side, wetR = mid - side;
        currentMax = juce::jmax (currentMax, std::abs (wetL), std::abs (wetR));

        // Equal power, so the sound does not dip in the middle of the dial
        const float angle = mixSmooth.getNextValue() * juce::MathConstants<float>::halfPi;
        const float dryGain = std::cos (angle), wetGain = std::sin (angle);
        left[i]  = dryL[i] * dryGain + wetL * wetGain;
        right[i] = dryR[i] * dryGain + wetR * wetGain;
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
