# Ambient Bloom DSP Implementation

## Overview
**v1.11.01 (Current)** - "Cloud Tank" Architecture.

Successfully implemented a clean, stable reverb engine replacing previous complex/unstable iterations. The current design uses a modulated Dattorro-style dual tank topology to creating lush, infinite decay "blooms" without the risk of digital feedback explosion.

## DSP Architecture (v1.11.01)

### Processing Chain
```
Input → Pre-Diffusion (Attack Smear) → Dual Tank Reverb (Cross-Feedback) → LPF Damping → Output
```
*(Note: Granular, Modal, and Freeze modules are temporarily bypassed to focus on the core reverb texture stability)*

### Active Parameters
1. **VOID** (was Bloom/Decay) - Controls the Reverb Tail Lenght (RT60).
   - *0%*: Short Room
   - *50%*: Large Hall
   - *100%*: Infinite Decay
2. **DRIFT** - Tape-style Modulation.
   - Controls LFO depth/rate on the internal allpasses.
   - High settings introduce "worn tape" pitch instability (0.05Hz - 0.4Hz).
3. **ATTACK** (was Darkness) - Input Diffusion / Smearing.
   - *0%*: Sharp transients (percussive start).
   - *100%*: Cloud attack (transients are smeared into a fade-in).
4. **DAMP** - High Frequency Damping within the feedback loop.
5. **MIX** - Dry/Wet balance.

## DSP Modules

### 1. **SpectralBlur** (Rebranded "Cloud Tank") (`Source/dsp/SpectralBlur.h/cpp`)
- **Topology**: 
  - **Pre-Diffusers**: 4x Modulated Allpasses per channel to soften input.
  - **Tanks**: 
    - Left Tank: 150ms Delay + 4x Series Allpasses.
    - Right Tank: 176ms Delay + 4x Series Allpasses.
    - Topologies are cross-fed (Left output feeds Right input).
- **Stability**:
  - Internal soft-clipping (`tanh`) restricts energy buildup > 3.0f.
  - No infinite accumulators implies mathematically stable gain.

## Changelog

### v1.11.01 - "Cloud Tank"
- **Label Change**: `BLOOM` renamed to `VOID` (Decay).
- **New Feature**: `ATTACK` parameter added (mapped to Diffusion Gain).
- **Tuning**: 
  - Increased Diffusion Gain (0.70) for "Cloudier" texture.
  - Adjusted Modulation for "Tape" feel.
- **Status**: Stable, Distortion-Free, and lush.

### v1.11.00 - "Reborn"
- **Rewrite**: Complete discard of v1.10.x code.
- **Architecture**: Adopted Dattorro Reverb structure.
- **Fix**: Solved persistent distortion/clipping issues.

### v1.10.x & Prior
- **Legacy**: Complex multi-tap accumulators (Depricated/Removed).
- **Issues**: Unstable gain loops, digital clipping.

## File Structure
```
null-reverb/
├── Source/
│   ├── PluginProcessor.h/cpp     ✅ Updated (Bypassed unused modules)
│   ├── PluginEditor.h/cpp        ✅ Updated UI Labels (Attributes -> Void/Attack)
│   ├── dsp/
│   │   ├── SpectralBlur.h/cpp    ✅ ACTIVE (The Cloud Tank Engine)
│   │   ├── Utilities.h           ✅ Helper tools
│   │   └── (Others temporarily disabled)
```

## Build Status
✅ **Compiles successfully** (v1.11.01)
✅ **Deployed** to VST3/AU folders.
✅ **Tested**: Stable ambient wash.

## Next Steps
- [ ] Re-introduce Granular/Freeze layers carefully on top of the stable tank?
- [ ] Enhance Stereo Width control (currently fixed topology).
