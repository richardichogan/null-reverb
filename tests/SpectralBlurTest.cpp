#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "dsp/SpectralBlur.h"

namespace
{
    constexpr double sampleRate = 48000.0;
    constexpr int samplesPerBlock = 512;
    constexpr double testDurationSeconds = 6.0;
    constexpr int totalSamples = static_cast<int>(sampleRate * testDurationSeconds);
    constexpr int channels = 2;

    constexpr float minDenseBlockRatio = 0.1f;
    constexpr float minRmsRetention = 0.8f;
    constexpr float silenceRmsThreshold = 1.0e-4f;
    constexpr float silencePeakThreshold = 5.0e-4f;
    constexpr float minTonalRatio = 5.8f;
    constexpr float maxRmsRetention = 1.35f;
    constexpr float maxHeadroomPeak = 1.05f;
    constexpr float maxHighBloomPeak = 1.3f;
    constexpr float maxHighBloomCrest = 4.0f;
    constexpr float maxImpulseWetPeak = 0.55f;
    constexpr float maxImpulseMixPeak = 0.95f;
    constexpr float maxImpulseCrest = 3.2f;
    constexpr float minImpulseDensity = 0.18f;
    constexpr int tonalFftOrder = 11; // 2048-point FFT
    constexpr int tonalFftSize = 1 << tonalFftOrder;

    struct BufferStats
    {
        float rms = 0.0f;
        float peak = 0.0f;
        float minBlockRms = 0.0f;
        float maxBlockRms = 0.0f;
        float silenceFraction = 0.0f;
    };

    void generatePulseTrain(juce::AudioBuffer<float>& buffer)
    {
        buffer.clear();

        const int pulseSpacing = static_cast<int>(sampleRate * 0.5); // every 500 ms
        const int pulseLength = static_cast<int>(sampleRate * 0.02); // 20 ms pulses

        for (int pulseStart = 0; pulseStart < buffer.getNumSamples(); pulseStart += pulseSpacing)
        {
            for (int n = 0; n < pulseLength && (pulseStart + n) < buffer.getNumSamples(); ++n)
            {
                const float env = 1.0f - static_cast<float>(n) / static_cast<float>(pulseLength);
                const float sampleValue = env; // simple ramp down pulse
                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    buffer.addSample(ch, pulseStart + n, sampleValue);
            }
        }
    }

    void generateConstantTone(juce::AudioBuffer<float>& buffer, float amplitude)
    {
        buffer.clear();

        const float twoPiOverFs = juce::MathConstants<float>::twoPi / static_cast<float>(sampleRate);
        float phase = 0.0f;

        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const float value = std::sin(phase) * amplitude;
            phase += twoPiOverFs * 440.0f;
            if (phase > juce::MathConstants<float>::twoPi)
                phase -= juce::MathConstants<float>::twoPi;

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.setSample(ch, sample, value);
        }
    }

    void generateImpulseTrain(juce::AudioBuffer<float>& buffer, float amplitude)
    {
        buffer.clear();
        const int spacing = static_cast<int>(sampleRate * 0.25); // every 250 ms
        const int width = static_cast<int>(sampleRate * 0.01);    // 10 ms pulse, no envelope
        for (int pos = 0; pos < buffer.getNumSamples(); pos += spacing)
        {
            const int end = std::min(pos + width, buffer.getNumSamples());
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                for (int n = pos; n < end; ++n)
                    buffer.setSample(ch, n, amplitude);
        }
    }

    BufferStats analyseBuffer(const juce::AudioBuffer<float>& buffer, int blockSize)
    {
        BufferStats stats;
        const int numChannels = buffer.getNumChannels();
        const int samples = buffer.getNumSamples();

        double sumSquares = 0.0;
        float peak = 0.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float* data = buffer.getReadPointer(ch);
            for (int n = 0; n < samples; ++n)
            {
                const float s = data[n];
                sumSquares += static_cast<double>(s) * static_cast<double>(s);
                peak = std::max(peak, std::abs(s));
            }
        }

        stats.rms = std::sqrt(sumSquares / static_cast<double>(samples * numChannels));
        stats.peak = peak;

        const int totalBlocks = (samples + blockSize - 1) / blockSize;
        float minRms = std::numeric_limits<float>::max();
        float maxRms = 0.0f;
        int quietBlocks = 0;

        for (int block = 0; block < totalBlocks; ++block)
        {
            const int start = block * blockSize;
            const int end = std::min(start + blockSize, samples);
            double blockSum = 0.0;
            int blockCount = (end - start) * numChannels;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float* data = buffer.getReadPointer(ch) + start;
                for (int n = 0; n < (end - start); ++n)
                {
                    const float s = data[n];
                    blockSum += static_cast<double>(s) * static_cast<double>(s);
                }
            }

            const float blockRms = blockCount > 0 ? std::sqrt(blockSum / static_cast<double>(blockCount)) : 0.0f;
            minRms = std::min(minRms, blockRms);
            maxRms = std::max(maxRms, blockRms);
            if (blockRms < 0.01f)
                ++quietBlocks;
        }

        stats.minBlockRms = minRms;
        stats.maxBlockRms = maxRms;
        stats.silenceFraction = totalBlocks > 0 ? static_cast<float>(quietBlocks) / static_cast<float>(totalBlocks) : 0.0f;
        return stats;
    }

    struct TestOutcome
    {
        std::string name;
        bool passed = false;
        std::string detail;
    };

    float measureFundamentalRetention(const juce::AudioBuffer<float>& buffer, float fundamentalHz)
    {
        if (buffer.getNumSamples() < tonalFftSize)
            return 0.0f;

        juce::dsp::FFT fft(tonalFftOrder);
        std::vector<float> fftData((size_t)tonalFftSize * 2, 0.0f);
        const int start = buffer.getNumSamples() - tonalFftSize;
        const float windowNorm = 2.0f / (float)tonalFftSize;

        for (int i = 0; i < tonalFftSize; ++i)
        {
            const float window = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * (float)i / (float)tonalFftSize);
            const float sample = buffer.getSample(0, start + i) * window;
            fftData[(size_t)2 * i] = sample * windowNorm;
            fftData[(size_t)2 * i + 1] = 0.0f;
        }

        fft.performFrequencyOnlyForwardTransform(fftData.data());

        const int fundamentalIndex = juce::jlimit(1, tonalFftSize / 2 - 1,
            (int)std::round(fundamentalHz * (float)tonalFftSize / (float)sampleRate));

        const float fundamentalMag = fftData[(size_t)fundamentalIndex];
        float avgMag = 0.0f;
        int avgCount = 0;
    const int guardBins = 34;
        for (int i = 1; i < tonalFftSize / 2; ++i)
        {
            if (std::abs(i - fundamentalIndex) <= guardBins)
                continue;
            avgMag += fftData[(size_t)i];
            ++avgCount;
        }
        if (avgCount == 0)
            avgCount = 1;
        avgMag /= (float)avgCount;

        return fundamentalMag / (avgMag + 1.0e-6f);
    }

    void printStats(const std::string& label, const BufferStats& stats)
    {
        std::cout << label << "\n"
                  << "  RMS: " << stats.rms
                  << "  Peak: " << stats.peak
                  << "  Block RMS min/max: " << stats.minBlockRms << " / " << stats.maxBlockRms
                  << "  Silence fraction: " << stats.silenceFraction * 100.0f << "%\n";
    }

    TestOutcome runPulseDensityTest()
    {
        juce::AudioBuffer<float> dry(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        generatePulseTrain(dry);
        wet.makeCopyOf(dry);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        blur.setParams(1.0f, 0.5f, 0.5f, 0.5f);
        blur.process(wet);

        const auto dryStats = analyseBuffer(dry, 2048);
        const auto wetStats = analyseBuffer(wet, 2048);

        printStats("[Pulse Density] Dry", dryStats);
        printStats("[Pulse Density] Wet", wetStats);

        const float rmsRatio = wetStats.rms / (dryStats.rms + 1.0e-6f);
        const float blockRatio = wetStats.minBlockRms / (wetStats.maxBlockRms + 1.0e-6f);

        TestOutcome outcome { "PulseDensity", true, "" };

        if (rmsRatio < minRmsRetention)
        {
            outcome.passed = false;
            outcome.detail += "Wet RMS drop (ratio=" + std::to_string(rmsRatio) + ")\n";
        }

        if (blockRatio < minDenseBlockRatio)
        {
            outcome.passed = false;
            outcome.detail += "Blocks still pulse-like (ratio=" + std::to_string(blockRatio) + ")\n";
        }

        if (wetStats.silenceFraction > 0.25f)
        {
            outcome.passed = false;
            outcome.detail += "Too many quiet blocks (silence fraction=" + std::to_string(wetStats.silenceFraction) + ")\n";
        }

        if (outcome.passed)
            outcome.detail = "Dense bloom maintained with >=80% RMS retention.";

        return outcome;
    }

    TestOutcome runSilenceIdleTest()
    {
        juce::AudioBuffer<float> dry(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        dry.clear();
        wet.makeCopyOf(dry);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        blur.setParams(1.0f, 0.5f, 0.5f, 0.5f);
        blur.process(wet);

        const auto wetStats = analyseBuffer(wet, 2048);
        printStats("[Silence Idle] Wet", wetStats);

        TestOutcome outcome { "SilenceIdle", true, "" };

        if (wetStats.rms > silenceRmsThreshold)
        {
            outcome.passed = false;
            outcome.detail += "Idle RMS above threshold (" + std::to_string(wetStats.rms) + ")\n";
        }

        if (wetStats.peak > silencePeakThreshold)
        {
            outcome.passed = false;
            outcome.detail += "Idle peak above threshold (" + std::to_string(wetStats.peak) + ")\n";
        }

        if (outcome.passed)
            outcome.detail = "Idle noise floor below -80 dB.";

        return outcome;
    }

    TestOutcome runGainRetentionTest()
    {
        juce::AudioBuffer<float> dry(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        generateConstantTone(dry, 0.25f);
        wet.makeCopyOf(dry);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        blur.setParams(0.7f, 0.35f, 0.35f, 0.35f);
        blur.process(wet);

        const auto dryStats = analyseBuffer(dry, 2048);
        const auto wetStats = analyseBuffer(wet, 2048);

        printStats("[Gain Retention] Dry", dryStats);
        printStats("[Gain Retention] Wet", wetStats);

        const float rmsRatio = wetStats.rms / (dryStats.rms + 1.0e-6f);

        TestOutcome outcome { "GainRetention", true, "" };

        if (rmsRatio < minRmsRetention)
        {
            outcome.passed = false;
            outcome.detail = "Gain loss detected (ratio=" + std::to_string(rmsRatio) + ")";
        }
        else if (rmsRatio > maxRmsRetention)
        {
            outcome.passed = false;
            outcome.detail = "Output too hot (ratio=" + std::to_string(rmsRatio) + ")";
        }
        else
        {
            outcome.detail = "RMS retained at " + std::to_string(rmsRatio * 100.0f) + "%";
        }

        return outcome;
    }

    TestOutcome runTonalIntegrityTest()
    {
        juce::AudioBuffer<float> dry(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        generateConstantTone(dry, 0.35f);
        wet.makeCopyOf(dry);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        blur.setParams(0.35f, 0.45f, 0.5f, 0.5f);
        blur.process(wet);

        const auto dryStats = analyseBuffer(dry, 2048);
    const auto wetStats = analyseBuffer(wet, 2048);

        printStats("[Tonal Integrity] Dry", dryStats);
        printStats("[Tonal Integrity] Wet", wetStats);

    const float toneRatio = measureFundamentalRetention(wet, 440.0f);

        TestOutcome outcome { "TonalIntegrity", true, "" };
        if (toneRatio < minTonalRatio)
        {
            outcome.passed = false;
            outcome.detail = "Fundamental lost in noise (ratio=" + std::to_string(toneRatio) + ")";
        }
        else
        {
            outcome.detail = "Fundamental energy ratio=" + std::to_string(toneRatio);
        }

        return outcome;
    }

    float measureBroadbandRatio(const juce::AudioBuffer<float>& buffer)
    {
        if (buffer.getNumSamples() < tonalFftSize)
            return 0.0f;

        juce::dsp::FFT fft(tonalFftOrder);
        std::vector<float> fftData((size_t)tonalFftSize * 2, 0.0f);
        const int start = buffer.getNumSamples() - tonalFftSize;
        const float windowNorm = 2.0f / (float)tonalFftSize;

        for (int i = 0; i < tonalFftSize; ++i)
        {
            const float window = 0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * (float)i / (float)tonalFftSize);
            const float sample = buffer.getSample(0, start + i) * window;
            fftData[(size_t)2 * i] = sample * windowNorm;
            fftData[(size_t)2 * i + 1] = 0.0f;
        }

        fft.performFrequencyOnlyForwardTransform(fftData.data());

        float maxMag = 0.0f;
        float avgMag = 0.0f;
        int count = 0;
        for (int i = 1; i < tonalFftSize / 2; ++i)
        {
            const float mag = fftData[(size_t)i];
            maxMag = std::max(maxMag, mag);
            avgMag += mag;
            ++count;
        }
        if (count == 0)
            return 0.0f;
        avgMag /= (float)count;
        return avgMag > 0.0f ? maxMag / (avgMag + 1.0e-6f) : 0.0f;
    }

    void printHighBloomTonalRatio()
    {
    juce::AudioBuffer<float> dry(channels, totalSamples);
    juce::AudioBuffer<float> wet(channels, totalSamples);
    generateConstantTone(dry, 0.35f);
    wet.makeCopyOf(dry);

    SpectralBlur blur;
    blur.prepare(sampleRate, samplesPerBlock);
	blur.setParams(1.0f, 0.45f, 0.5f, 0.5f);
    blur.process(wet);

    const float toneRatio = measureFundamentalRetention(wet, 440.0f);
    const float broadbandRatio = measureBroadbandRatio(wet);
    const auto wetStats = analyseBuffer(wet, 2048);
    const float crest = wetStats.peak / (wetStats.rms + 1.0e-6f);
    std::cout << "[Debug] High-bloom tonal ratio=" << toneRatio
          << " | broadband ratio=" << broadbandRatio
          << " | peak=" << wetStats.peak
          << " | crest=" << crest << "\n";
    }

    TestOutcome runHighBloomNoiseTest()
    {
        juce::AudioBuffer<float> dry(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        generateConstantTone(dry, 0.35f);
        wet.makeCopyOf(dry);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        blur.setParams(1.0f, 0.45f, 0.5f, 0.5f);
        blur.process(wet);

        const float broadbandRatio = measureBroadbandRatio(wet);
        TestOutcome outcome { "HighBloomNoise", true, "" };

        if (broadbandRatio < minTonalRatio)
        {
            outcome.passed = false;
            outcome.detail = "High bloom collapsed to broadband noise (ratio=" + std::to_string(broadbandRatio) + ")";
        }
        else
        {
            outcome.detail = "High bloom tonal/broadband ratio=" + std::to_string(broadbandRatio);
        }

        return outcome;
    }

    TestOutcome runHighBloomStabilityTest()
    {
        juce::AudioBuffer<float> dry(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        generateConstantTone(dry, 0.65f);
        wet.makeCopyOf(dry);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        blur.setParams(0.85f, 0.45f, 0.5f, 0.5f);
        blur.process(wet);

        const auto wetStats = analyseBuffer(wet, 1024);
        const float crest = wetStats.peak / (wetStats.rms + 1.0e-6f);

        TestOutcome outcome { "HighBloomStability", true, "" };

        if (wetStats.peak > maxHighBloomPeak)
        {
            outcome.passed = false;
            outcome.detail += "Peak exceeded headroom (" + std::to_string(wetStats.peak) + ")\n";
        }

        if (crest > maxHighBloomCrest)
        {
            outcome.passed = false;
            outcome.detail += "Crest factor exploded (" + std::to_string(crest) + ")\n";
        }

        if (outcome.passed)
        {
            outcome.detail = "Peak=" + std::to_string(wetStats.peak)
                           + " crest=" + std::to_string(crest);
        }

        return outcome;
    }

    TestOutcome runOutputHeadroomTest()
    {
        juce::AudioBuffer<float> dry(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        generateConstantTone(dry, 0.7f);
        wet.makeCopyOf(dry);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        blur.setParams(1.0f, 0.35f, 0.5f, 0.5f);
        blur.process(wet);

        const auto wetStats = analyseBuffer(wet, 1024);
        TestOutcome outcome { "OutputHeadroom", true, "Peak=" + std::to_string(wetStats.peak) };

        if (wetStats.peak > maxHeadroomPeak)
        {
            outcome.passed = false;
            outcome.detail = "Peak exceeded headroom (" + std::to_string(wetStats.peak) + ")";
        }

        return outcome;
    }

    TestOutcome runImpulseMixStabilityTest()
    {
        juce::AudioBuffer<float> impulse(channels, totalSamples);
        juce::AudioBuffer<float> wet(channels, totalSamples);
        generateImpulseTrain(impulse, 1.0f);
        wet.makeCopyOf(impulse);

        SpectralBlur blur;
        blur.prepare(sampleRate, samplesPerBlock);
        // Use damp=0.0f to ensure full bloom density for stability test
        blur.setParams(0.9f, 0.4f, 0.5f, 0.0f);
        blur.process(wet);

        const auto wetStats = analyseBuffer(wet, 1024);
        const float wetRatio = wetStats.minBlockRms / (wetStats.maxBlockRms + 1.0e-6f);

        juce::AudioBuffer<float> mix50(channels, totalSamples);
        mix50.makeCopyOf(wet);
        mix50.applyGain(0.5f);
        for (int ch = 0; ch < channels; ++ch)
            mix50.addFrom(ch, 0, impulse, ch, 0, totalSamples, 0.5f);

        const auto mixStats = analyseBuffer(mix50, 1024);
        const float mixCrest = mixStats.peak / (mixStats.rms + 1.0e-6f);

        TestOutcome outcome { "ImpulseMixStability", true, "" };

        if (wetStats.peak > maxImpulseWetPeak)
        {
            outcome.passed = false;
            outcome.detail += "Wet impulse peak too hot (" + std::to_string(wetStats.peak) + ")\n";
        }

        if (wetRatio < minImpulseDensity)
        {
            outcome.passed = false;
            outcome.detail += "Wet blocks still pulse-like (ratio=" + std::to_string(wetRatio) + ")\n";
        }

        if (mixStats.peak > maxImpulseMixPeak)
        {
            outcome.passed = false;
            outcome.detail += "50% mix peak too hot (" + std::to_string(mixStats.peak) + ")\n";
        }

        if (mixCrest > maxImpulseCrest)
        {
            outcome.passed = false;
            outcome.detail += "50% mix crest factor too sharp (" + std::to_string(mixCrest) + ")\n";
        }

        if (outcome.passed)
            outcome.detail = "Wet peak=" + std::to_string(wetStats.peak)
                             + " mix peak=" + std::to_string(mixStats.peak)
                             + " crest=" + std::to_string(mixCrest);

        return outcome;
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    printHighBloomTonalRatio();

    std::vector<TestOutcome> results;
    results.push_back(runPulseDensityTest());
    results.push_back(runSilenceIdleTest());
    results.push_back(runGainRetentionTest());
    results.push_back(runTonalIntegrityTest());
    results.push_back(runHighBloomNoiseTest());
    results.push_back(runHighBloomStabilityTest());
    results.push_back(runOutputHeadroomTest());
    results.push_back(runImpulseMixStabilityTest());

    bool allPassed = true;
    for (const auto& result : results)
    {
        std::cout << "[" << result.name << "] " << (result.passed ? "PASS" : "FAIL")
                  << " -> " << result.detail << "\n";
        allPassed = allPassed && result.passed;
    }

    if (allPassed)
    {
        std::cout << "[PASS] SpectralBlur cleared density, idle, and gain tests.\n";
        return 0;
    }

    std::cout << "[FAIL] One or more SpectralBlur behavioural tests failed.\n";
    return 1;
}
