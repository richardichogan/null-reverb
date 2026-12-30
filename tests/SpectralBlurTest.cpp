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

    constexpr float silenceRmsThreshold = 1.0e-4f;
    constexpr float silencePeakThreshold = 5.0e-4f;
    constexpr float minTonalRatio = 5.8f;
    constexpr float maxHeadroomPeak = 1.05f;
    constexpr float maxHighBloomPeak = 1.3f;
    constexpr float maxHighBloomCrest = 4.0f;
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

    // ---- What each dial promises ----

    // Half a second of noise, then silence, with one set of dials
    juce::AudioBuffer<float> playNoise(double fs, float bloom, float drift, float attack, float damp,
                                       double seconds, bool freezeAfterOneSecond = false)
    {
        juce::AudioBuffer<float> out(channels, static_cast<int>(fs * seconds));
        out.clear();
        juce::Random random(7);
        for (int n = 0; n < static_cast<int>(fs * 0.5); ++n)
        {
            const float value = (random.nextFloat() * 2.0f - 1.0f) * 0.35f;
            for (int ch = 0; ch < channels; ++ch)
                out.setSample(ch, n, value);
        }

        SpectralBlur blur;
        blur.prepare(fs, samplesPerBlock);
        blur.setParams(bloom, drift, attack, damp);
        for (int start = 0; start < out.getNumSamples(); start += samplesPerBlock)
        {
            if (freezeAfterOneSecond && start > fs)
                blur.setFreeze(true);
            float* parts[] = { out.getWritePointer(0, start), out.getWritePointer(1, start) };
            juce::AudioBuffer<float> block(parts, channels, std::min(samplesPerBlock, out.getNumSamples() - start));
            blur.process(block);
        }
        return out;
    }

    float levelDb(const juce::AudioBuffer<float>& b, double fs, double from, double length = 0.2)
    {
        return juce::Decibels::gainToDecibels(b.getRMSLevel(0, static_cast<int>(from * fs), static_cast<int>(length * fs)), -200.0f);
    }

    // Rough centre of the sound in Hz
    float brightness(const juce::AudioBuffer<float>& b, double fs, double from)
    {
        double change = 0.0, energy = 1.0e-20;
        const auto* d = b.getReadPointer(0);
        for (int i = static_cast<int>(from * fs); i < static_cast<int>((from + 0.5) * fs); ++i)
        {
            change += (d[i] - d[i - 1]) * (d[i] - d[i - 1]);
            energy += d[i] * d[i];
        }
        return static_cast<float>(fs / juce::MathConstants<double>::twoPi * std::sqrt(change / energy));
    }

    TestOutcome check(const std::string& name, bool passed, const std::string& detail) { return { name, passed, detail }; }

    TestOutcome runDampTest()
    {
        const auto bright = playNoise(sampleRate, 0.5f, 0.3f, 0.2f, 0.0f, 2.0);
        const auto middle = playNoise(sampleRate, 0.5f, 0.3f, 0.2f, 0.5f, 2.0);
        const auto dark = playNoise(sampleRate, 0.5f, 0.3f, 0.2f, 1.0f, 2.0);
        const float a = brightness(bright, sampleRate, 1.0), b = brightness(middle, sampleRate, 1.0), c = brightness(dark, sampleRate, 1.0);
        return check("DampGetsDarker", a > b * 1.5f && b > c * 1.5f && levelDb(bright, sampleRate, 1.0) > -40.0f,
                     std::to_string(a) + " > " + std::to_string(b) + " > " + std::to_string(c) + " Hz");
    }

    TestOutcome runAttackTest()
    {
        const auto fast = playNoise(sampleRate, 0.5f, 0.3f, 0.0f, 0.5f, 2.0);
        const auto slow = playNoise(sampleRate, 0.5f, 0.3f, 1.0f, 0.5f, 2.0);
        const float early = levelDb(fast, sampleRate, 0.1) - levelDb(slow, sampleRate, 0.1);
        return check("AttackSwells", early > 12.0f && levelDb(slow, sampleRate, 1.0) > levelDb(slow, sampleRate, 0.3) + 6.0f,
                     "slow setting is " + std::to_string(early) + " dB quieter at the start");
    }

    TestOutcome runVoidTest()
    {
        const auto small = playNoise(sampleRate, 0.0f, 0.3f, 0.0f, 0.0f, 5.0);
        const auto large = playNoise(sampleRate, 1.0f, 0.3f, 0.0f, 0.0f, 5.0);
        const float lost = levelDb(small, sampleRate, 0.6) - levelDb(small, sampleRate, 2.6);
        const float kept = levelDb(large, sampleRate, 0.6) - levelDb(large, sampleRate, 4.6);
        return check("VoidSetsLength", lost > 50.0f && kept < 10.0f,
                     "small loses " + std::to_string(lost) + " dB in 2s, large " + std::to_string(kept) + " dB in 4s");
    }

    TestOutcome runFreezeTest()
    {
        const auto held = playNoise(sampleRate, 0.3f, 0.6f, 0.0f, 0.8f, 20.0, true);
        const float change = levelDb(held, sampleRate, 18.0, 1.5) - levelDb(held, sampleRate, 2.0, 1.5);
        const float tone = brightness(held, sampleRate, 19.0) / brightness(held, sampleRate, 2.0);
        return check("FreezeHolds", std::abs(change) < 1.5f && tone > 0.85f && tone < 1.18f,
                     "level moved " + std::to_string(change) + " dB in 16s");
    }

    TestOutcome runSampleRateTest()
    {
        const auto fade = [](double fs)
        {
            const auto b = playNoise(fs, 0.4f, 0.3f, 0.2f, 0.5f, 4.0);
            return levelDb(b, fs, 1.0, 0.5) - levelDb(b, fs, 3.0, 0.5);
        };
        const float a = fade(44100.0), b = fade(48000.0), c = fade(96000.0);
        return check("SameAtEverySampleRate", std::abs(a - b) < 3.0f && std::abs(c - b) < 3.0f,
                     "fades " + std::to_string(a) + ", " + std::to_string(b) + ", " + std::to_string(c) + " dB");
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI juceInit;

    printHighBloomTonalRatio();

    std::vector<TestOutcome> results;
    results.push_back(runSilenceIdleTest());
    results.push_back(runTonalIntegrityTest());
    results.push_back(runHighBloomNoiseTest());
    results.push_back(runHighBloomStabilityTest());
    results.push_back(runOutputHeadroomTest());
    results.push_back(runDampTest());
    results.push_back(runAttackTest());
    results.push_back(runVoidTest());
    results.push_back(runFreezeTest());
    results.push_back(runSampleRateTest());

    bool allPassed = true;
    for (const auto& result : results)
    {
        std::cout << "[" << result.name << "] " << (result.passed ? "PASS" : "FAIL")
                  << " -> " << result.detail << "\n";
        allPassed = allPassed && result.passed;
    }

    if (allPassed)
    {
        std::cout << "[PASS] SpectralBlur passed every test.\n";
        return 0;
    }

    std::cout << "[FAIL] One or more SpectralBlur behavioural tests failed.\n";
    return 1;
}
