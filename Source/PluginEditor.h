/*
  ==============================================================================
    PluginEditor.h
    Null Reverb - the window
  ==============================================================================
*/

#pragma once
#include "PluginProcessor.h"
#include "look/BlackGlass.h"

class NullReverbAudioProcessorEditor : public glass::Editor
{
public:
    explicit NullReverbAudioProcessorEditor (NullReverbAudioProcessor&);

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NullReverbAudioProcessorEditor)
};
