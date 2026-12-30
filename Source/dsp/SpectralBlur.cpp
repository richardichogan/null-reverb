/*
  ==============================================================================
    SpectralBlur.cpp
    Null Reverb - the reverb engine
  ==============================================================================
*/

#include "SpectralBlur.h"

namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    // Lengths in samples at 48 kHz
    constexpr float diffuserLengths[] = { 223.0f, 337.0f, 577.0f, 761.0f };
    constexpr float tankLengthsA[]    = { 379.0f, 1109.0f, 2963.0f, 4421.0f };
    constexpr float tankLengthsB[]    = { 461.0f, 1277.0f, 3181.0f, 4639.0f };
    constexpr float delayLengthA = 7200.0f, delayLengthB = 8448.0f;

    // Average time once round a tank, which sets how quickly the tail fades
    constexpr float loopSeconds = 0.355f;

    constexpr float shortestSwell = 0.004f, longestSwell = 1.0f;

    // Untouched at normal levels, rounded off when loud, never above 1
    inline float limit (float x)
    {
        const float a = std::abs (x);
        if (a < 0.6f) return x;
        return std::copysign (0.6f + 0.4f * std::tanh ((a - 0.6f) * 2.5f), x);
    }
}

void SpectralBlur::prepare (double sampleRate, int)
{
    fs = sampleRate;
    scale = (float) (sampleRate / 48000.0);

    for (int i = 0; i < 4; ++i)
    {
        diffuser[(size_t) i].prepare (diffuserLengths[i] * scale, (float) i * 1.3f);
        tankA[(size_t) i].prepare (tankLengthsA[i] * scale, (float) i * 1.7f);
        tankB[(size_t) i].prepare (tankLengthsB[i] * scale, (float) i * 1.7f + 2.1f);
    }

    lengthA = juce::roundToInt (delayLengthA * scale);
    lengthB = juce::roundToInt (delayLengthB * scale);
    delayA.resize (lengthA + 8);
    delayB.resize (lengthB + 8);
    swell.resize ((int) ((longestSwell + 0.05f) * (float) fs) + 8);

    // The swell: many small copies of the sound, growing louder, scattered so none stands out
    juce::Random random (1979);
    float sum = 0.0f;
    for (int i = 0; i < numTaps; ++i)
    {
        auto& tap = taps[(size_t) i];
        tap.time = ((float) i + random.nextFloat()) / (float) numTaps;
        const float level = std::pow (tap.time, 1.5f);
        tap.gainA = random.nextBool() ? level : -level;
        tap.gainB = random.nextBool() ? level : -level;
        sum += level * level;
    }
    for (auto& tap : taps)
    {
        tap.gainA /= std::sqrt (sum);
        tap.gainB /= std::sqrt (sum);
    }

    lowPassA = lowPassB = highPassState = tapPhase = 0.0f;
    highPassCoef = 1.0f - std::exp (-twoPi * 25.0f / (float) fs);

    const auto coefFor = [this] (float seconds) { return 1.0f - std::exp (-1.0f / (seconds * (float) fs)); };
    decay.coef = damping.coef = depth.coef = inputGain.coef = coefFor (0.03f);
    swellTime.coef = coefFor (0.15f);
    freeze.coef = coefFor (0.04f);
    freeze.now = 0.0f;

    firstParams = true;
    initialised = true;
}

void SpectralBlur::setParams (float bloom, float drift, float attack, float damp)
{
    // Void: seconds for the tail to fade by 60 dB, 1.2 at the bottom to 60 at the top
    const float tail = 1.2f * std::pow (50.0f, bloom);
    decay.target = std::pow (10.0f, -3.0f * loopSeconds / tail);

    // Long tails pile up, so let in a little less as the void opens
    inputGain.target = 0.95f * std::pow (1.0f - decay.target * decay.target, 0.36f);

    // Damp: the tail loses its top end faster as this goes up
    const float cutoff = juce::jmin (18000.0f * std::pow (0.035f, damp), (float) fs * 0.45f);
    damping.target = 1.0f - std::exp (-twoPi * cutoff / (float) fs);

    // Attack: squared, so the lower half of the dial gives fine control
    swellTime.target = (shortestSwell + (longestSwell - shortestSwell) * attack * attack) * (float) fs;

    // Drift: deeper and a little faster
    depth.target = drift * 14.0f * scale;
    modRate = twoPi * juce::jmap (drift, 0.05f, 0.45f) / (float) fs;

    if (firstParams)
    {
        for (auto* g : { &decay, &inputGain, &damping, &swellTime, &depth })
            g->now = g->target;
        firstParams = false;
    }
}

void SpectralBlur::process (juce::AudioBuffer<float>& audio)
{
    if (! initialised) return;

    auto* left = audio.getWritePointer (0);
    auto* right = audio.getNumChannels() > 1 ? audio.getWritePointer (1) : nullptr;

    freeze.target = freezeTarget;

    for (int n = 0; n < audio.getNumSamples(); ++n)
    {
        // Hold arrives smoothly, then locks exactly so nothing leaks away
        float hold = freeze.next();
        if (freeze.target > 0.5f && hold > 0.9995f) hold = freeze.now = 1.0f;
        if (freeze.target < 0.5f && hold < 0.0005f) hold = freeze.now = 0.0f;
        const float open = 1.0f - hold;

        const float feedback = decay.next() + (1.0f - decay.now) * hold;
        const float lowPass = damping.next();
        const float movement = depth.next();
        const float tankMovement = movement * open;
        const float gain = inputGain.next() * open;
        const float swellSamples = swellTime.next();

        float in = left[n];
        if (right != nullptr) in = 0.5f * (in + right[n]);

        // Take out rumble, which would otherwise build up in a long tail
        highPassState += highPassCoef * (in - highPassState);
        in -= highPassState;

        for (int i = 0; i < 4; ++i)
            in = diffuser[(size_t) i].process (in, 0.65f, movement * 0.15f, modRate * 1.2f);

        swell.write (in);
        float inA = 0.0f, inB = 0.0f;
        for (const auto& tap : taps)
        {
            const float s = swell.linear (1.0f + tap.time * swellSamples);
            inA += s * tap.gainA;
            inB += s * tap.gainB;
        }

        // Each tank feeds the other
        float a = inA * gain + delayB.at (lengthB) * feedback;
        float b = inB * gain + delayA.at (lengthA) * feedback;

        lowPassA += lowPass * (a - lowPassA);
        lowPassB += lowPass * (b - lowPassB);
        a = lowPassA + (a - lowPassA) * hold;
        b = lowPassB + (b - lowPassB) * hold;

        for (int i = 0; i < 4; ++i)
        {
            a = tankA[(size_t) i].process (a, 0.5f, tankMovement, modRate * (1.0f + (float) i * 0.2f));
            b = tankB[(size_t) i].process (b, 0.5f, tankMovement, modRate * (1.1f + (float) i * 0.22f));
        }

        delayA.write (limit (a));
        delayB.write (limit (b));

        // Listening points that wander slowly, so even a held chord keeps breathing
        tapPhase += modRate * 0.7f;
        if (tapPhase > twoPi) tapPhase -= twoPi;
        const float sway = std::sin (tapPhase) * movement, sway2 = std::cos (tapPhase) * movement;

        const float outL = delayA.cubic (256.0f * scale + sway + movement) - delayA.cubic (2000.0f * scale + sway2)
                         + delayB.cubic (1500.0f * scale - sway) - delayA.cubic (4000.0f * scale - sway2);
        const float outR = delayB.cubic (333.0f * scale + sway2 + movement) - delayB.cubic (2300.0f * scale + sway)
                         + delayA.cubic (1700.0f * scale - sway2) - delayB.cubic (4200.0f * scale - sway);

        left[n] = limit (outL);
        if (right != nullptr) right[n] = limit (outR);
    }
}
