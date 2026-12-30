# Null Reverb

A dark, atmospheric reverb plugin from Null Invocation.

## Features

- **Room Size:** Controls the size of the reverb space
- **Damping:** High-frequency absorption for natural decay
- **Wet/Dry Mix:** Independent control over wet and dry signals
- **Width:** Stereo field control
- **Output Gain:** Final output level adjustment

## Building

### Prerequisites
- CMake 3.15+
- Xcode (macOS)
- JUCE Framework (fetched with the repo, see below)

### macOS
```bash
git clone --recurse-submodules https://github.com/richardichogan/null-reverb.git
cd null-reverb
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

### Quick Build & Deploy
```bash
./build_and_deploy.sh
```

This will build the plugin, create the installer, and upload to Azure Storage.

## Default Test → Build → Copy Loop

Use this sequence every time you cut a new Ambient Bloom build. It keeps the DSP validated, the binaries up to date, and drops tagged copies into the plugin folders automatically.

1. **Run the regression test suite** (must pass before touching a DAW):
   ```bash
   cd /Users/richardhogan/Null-Invocation/null-reverb/build
   ./SpectralBlurTest
   ```

2. **Build every plugin target** (AU, VST3, Standalone) once the tests are green:
   ```bash
   cmake --build . --target NullReverb_All
   ```

3. **Deploy/copy artefacts for testing** (default names plus a version-tagged copy, e.g. `v1.10.01`). Update the version token to match the UI string in `PluginEditor.cpp` so the plug-in reports the same build you just deployed. **Always delete previous version-tagged bundles before copying a new one so Live/Logic don't cache stale builds.**
   ```bash
   cd /Users/richardhogan/Null-Invocation/null-reverb
   find "$HOME/Library/Audio/Plug-Ins/VST3" -maxdepth 1 -type d -name "Ambient Bloom v*.vst3" -exec rm -rf {} +
   find "$HOME/Library/Audio/Plug-Ins/Components" -maxdepth 1 -type d -name "Ambient Bloom v*.component" -exec rm -rf {} +
   cp -R build/NullReverb_artefacts/VST3/Ambient\ Bloom.vst3 \
	   "$HOME/Library/Audio/Plug-Ins/VST3/Ambient Bloom.vst3"
    cp -R build/NullReverb_artefacts/VST3/Ambient\ Bloom.vst3 \
   "$HOME/Library/Audio/Plug-Ins/VST3/Ambient Bloom v1.10.05.vst3"
   cp -R build/NullReverb_artefacts/AU/Ambient\ Bloom.component \
	   "$HOME/Library/Audio/Plug-Ins/Components/Ambient Bloom.component"
    cp -R build/NullReverb_artefacts/AU/Ambient\ Bloom.component \
   "$HOME/Library/Audio/Plug-Ins/Components/Ambient Bloom v1.10.05.component"
   ```

   Once the files are in place, open Ableton Live ➜ **Settings ▸ Plug-Ins** and hit **Rescan** so the new `Ambient Bloom v1.10.05` bundles are indexed immediately (no need to trash caches unless the scan still shows an older build).

4. **Commit & push the build metadata** so GitHub mirrors the exact binary you just installed:
   ```bash
   git status
   git add .
   git commit -m "v1.10.05"
   git push origin main
   ```

5. **(Optional)** If you also need the Standalone or helper binaries, grab them from `build/NullReverb_artefacts/Standalone` and `build/NullReverb_artefacts/Helpers` respectively.

Following these steps guarantees every beta drop is test-verified, rebuilt, and copied into the plugin folders without any extra reminders.

## Installation

Download the installer from:
`https://nullinvea6mnr54in6es.blob.core.windows.net/downloads/NullReverb_Mac_v1.0.0.zip`

That installer was made before the registration screen was removed, so it still asks for a key. Until it is replaced, build from source instead.

## License

Free to use. No registration or key needed.

## Technical Details

- **Sample Rate:** Up to 192kHz
- **Format:** VST3, AU, Standalone
- **Tail:** 3 seconds

## Credits

Developed by Null Invocation, 2026.
