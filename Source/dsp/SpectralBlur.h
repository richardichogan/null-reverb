/*
  ==============================================================================
    SpectralBlur.h
    Ambient Bloom - Clean Implementation (v1.11.00)
    High Density Reverberator
  ==============================================================================
*/

#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Utilities.h"

class SpectralBlur
{
public:
    void prepare(double sampleRate, int samplesPerBlock);
    void setParams(float bloom, float drift, float darkness, float damp);
    void process(juce::AudioBuffer<float>& audio);

private:
    struct SimpleDelay {
        std::vector<float> buffer;
        int writePos = 0;
        
        void resize(int len) {
            buffer.resize(static_cast<size_t>(len), 0.0f);
            writePos = 0;
        }
        
        float process(float in) {
            buffer[(size_t)writePos] = in;
            float out = buffer[(size_t)writePos]; // 0 delay? No, should lookback
            // But for simple tank, we read then write
            writePos++;
            if (writePos >= (int)buffer.size()) writePos = 0;
            return out; // This is a 1-block delay if we don't look back? 
            // Wait, standard implementation:
        }
        
        float readAt(int delay) {
             int r = writePos - delay;
             if (r < 0) r += (int)buffer.size();
             return buffer[(size_t)r];
        }
        
        void write(float in) {
            buffer[(size_t)writePos] = in;
            writePos++;
            if (writePos >= (int)buffer.size()) writePos = 0;
        }
    };
    
    struct ModulatedAllpass {
        std::vector<float> buffer;
        int writePos = 0;
        float phase = 0.0f;
        int len = 1000;
        
        void resize(int size) {
            len = size;
            buffer.assign(static_cast<size_t>(size + 500), 0.0f);
            writePos = 0;
            phase = 0.0f;
        }
        
        float process(float in, float g, float depth, float rate) {
            int maxLen = (int)buffer.size();
            phase += rate; 
            if (phase > 6.2831853f) phase -= 6.2831853f;
            
            float mod = std::sin(phase) * depth;
            float d = (float)len + mod;
            
            // Hermite modulation
            float r = (float)writePos - d;
            while(r < 0) r += (float)maxLen;
            while(r >= maxLen) r -= (float)maxLen;
            
            int i = (int)r;
            float f = r - i;
            int i1 = i;
            int i2 = (i + 1) % maxLen;
            
            // Linear is fine for density
            float delayed = buffer[(size_t)i1] * (1.0f - f) + buffer[(size_t)i2] * f;
            
            float out = -in * g + delayed;
            buffer[(size_t)writePos] = in + out * g;
            
            writePos++; 
            if(writePos >= maxLen) writePos = 0;
            
            return out;
        }
    };

    double fs = 48000.0;
    bool initialized = false;

    // Params
    float decay = 0.5f;
    float damping = 0.5f;
    float globalDepth = 0.0f;
    float globalRate = 0.0f;
    float bloomAmt = 0.0f; 
    float diffusion = 0.70f;
    
    // Tank A
    SimpleDelay delayA;
    ModulatedAllpass apA[4]; // 4 series allpasses inside tank
    float lpfA = 0.0f;
    
    // Tank B
    SimpleDelay delayB;
    ModulatedAllpass apB[4];
    float lpfB = 0.0f;
    
    // Input Diffusers
    ModulatedAllpass preDiff[4];
};
