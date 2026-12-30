/*
  ==============================================================================
    SpectralBlur.h
    Null Reverb - the reverb engine

    input -> diffusers -> swell line -> two cross-fed tanks -> moving taps

    Every length is given in seconds or in samples at 48 kHz and scaled to the
    real sample rate, so the reverb sounds the same in every project.
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

class SpectralBlur
{
public:
    void prepare (double sampleRate, int samplesPerBlock);

    // All 0 to 1.
    // bloom  (Void)   how long the tail lasts, about 1 second to 1 minute
    // drift           how much the tail moves
    // attack          how slowly the reverb swells in, straight away to about 1 second
    // damp            0 = bright, 1 = dark
    void setParams (float bloom, float drift, float attack, float damp);

    // Holds whatever is in the tail, and lets nothing new in, until released
    void setFreeze (bool shouldHold) { freezeTarget = shouldHold ? 1.0f : 0.0f; }

    void process (juce::AudioBuffer<float>& audio);

    // How long the tail takes to fade by 60 dB
    static float tailSeconds (float bloom) { return 1.2f * std::pow (50.0f, bloom); }

private:
    // Circular buffer that can be read between samples
    struct Line
    {
        std::vector<float> buffer;
        int pos = 0;

        void resize (int len)
        {
            buffer.assign ((size_t) len, 0.0f);
            pos = 0;
        }

        void write (float in)
        {
            buffer[(size_t) pos] = in;
            if (++pos >= (int) buffer.size()) pos = 0;
        }

        float at (int delay) const
        {
            int r = pos - delay;
            if (r < 0) r += (int) buffer.size();
            return buffer[(size_t) r];
        }

        float linear (float delay) const
        {
            const int i = (int) delay;
            const float f = delay - (float) i;
            return at (i) + f * (at (i + 1) - at (i));
        }

        // Smoother than a straight line between samples, so movement does not dull the tail
        float cubic (float delay) const
        {
            const int i = (int) delay;
            const float f = delay - (float) i;
            const float a = at (i - 1), b = at (i), c = at (i + 1), d = at (i + 2);
            const float m1 = 0.5f * (c - a), m2 = 0.5f * (d - b);
            const float f2 = f * f, f3 = f2 * f;
            return (2 * f3 - 3 * f2 + 1) * b + (f3 - 2 * f2 + f) * m1
                 + (3 * f2 - 2 * f3) * c + (f3 - f2) * m2;
        }
    };

    struct Allpass
    {
        Line line;
        float length = 1000.0f;
        float phase = 0.0f;

        void prepare (float lengthInSamples, float startPhase)
        {
            length = std::round (lengthInSamples);
            phase = startPhase;
            line.resize ((int) (length * 1.1f) + 128);
        }

        float process (float in, float g, float depth, float rate)
        {
            phase += rate;
            if (phase > juce::MathConstants<float>::twoPi) phase -= juce::MathConstants<float>::twoPi;

            const float delayed = line.cubic (length + std::sin (phase) * depth);
            const float out = delayed - in * g;
            line.write (in + out * g);
            return out;
        }
    };

    // Glides to a new value so that turning a dial never clicks
    struct Glide
    {
        float now = 0.0f, target = 0.0f, coef = 0.001f;
        float next() { return now += coef * (target - now); }
    };

    static constexpr int numTaps = 48;
    struct Tap { float time, gainA, gainB; };

    double fs = 48000.0;
    float scale = 1.0f;
    bool initialised = false;
    bool firstParams = true;

    std::array<Allpass, 4> diffuser, tankA, tankB;
    Line swell, delayA, delayB;
    std::array<Tap, numTaps> taps {};

    int lengthA = 0, lengthB = 0;
    float lowPassA = 0.0f, lowPassB = 0.0f;
    float highPassState = 0.0f, highPassCoef = 0.0f;
    float tapPhase = 0.0f;

    Glide decay, damping, depth, swellTime, inputGain, freeze;
    float freezeTarget = 0.0f;
    float modRate = 0.0f;
};
