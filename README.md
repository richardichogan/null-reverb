# Null Reverb

A dark, drifting reverb for Ableton Live and other hosts (AU, VST3, or on its own).

The picture is a black hole, with light bent round it. It grows with the size of the space and brightens with the sound going in. Drag it up or down to change Void.

| Control | What it does |
| --- | --- |
| Void | The size of the space, from about a second of tail to a minute |
| Attack | How slowly the reverb swells in behind the sound |
| Drift | Slow movement, so a long tail never sits still |
| Damp | How quickly the top fades |
| Width | From mono to wider than the original |
| Mix | Dry against wet |
| Freeze | Holds whatever is in there until you let go |

Free to use. No registration or key needed.

## Build it

```bash
git clone --recurse-submodules https://github.com/richardichogan/null-reverb.git
cd null-reverb
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

To measure the sound, build and run the tests:

```bash
cmake --build build --target SpectralBlurTest && ./build/SpectralBlurTest
```

`build_and_deploy.sh` is the maintainer's release script. It replaces installed copies of the plug-in and uploads a new installer.

## Download

There is a [Mac installer](https://nullinvea6mnr54in6es.blob.core.windows.net/downloads/NullReverb_Mac_v1.0.0.zip), but it holds the old version, with the old sound and a registration screen that still asks for a key. Until it is replaced, build from source instead.

## Status

Beta. The window uses the Hanken Grotesk typeface, under the SIL Open Font License (`Source/look/fonts/LICENSE`).

Made by Null Invocation, 2026.
