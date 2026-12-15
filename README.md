# DsampleLibrary 1.0

Independent Windows sampler project designed to produce both:
- **DsampleLibrary.exe** (JUCE Standalone)
- **DsampleLibrary.vst3** (VST3 instrument)

## Current source features
- 20 sample slots in a 5 × 4 grid.
- Load audio files into each slot (WAV, AIFF, FLAC, OGG and MP3 where supported by JUCE codecs).
- Click a slot or send MIDI notes 36–55 to trigger slots 1–20.
- Waveform preview.
- Basic volume and pitch playback controls.
- Send destination selector: Wave, Studio, DJ, Grain, Drums and Pads.
- WAV export for the selected slot (at the sample's own rate).
- **Grain – generative ambient engine** (up to 96 overlapping grains):
  - Density, Size, Position, Spray, Pitch Spread, Shimmer (octave-up grains), Reverse, Width, Drift (self-moving playhead), Tone.
  - **Source: blend all slots** – every loaded slot feeds one grain cloud, scanned at the same relative position. Samples are loudness-matched on load so quiet ones sit evenly in the blend. **FOCUS** tilts the blend toward the selected slot (0 = all equal).
  - **Freeze** holds the playhead for a static drone.
  - **Grain Vol** – separate master volume for Grain, up to +12 dB, with soft saturation instead of hard clipping.
  - **Render Mix** – bounces the grain blend to one stereo 24-bit/48 kHz WAV (15 s – 5 min) with fades, normalised to -1 dBFS. Choosing the Grain destination and pressing SEND SOUND does the same.
- Plugin state stores sample file paths and selected destination.

## Build on Windows

Requirements:
- Windows 10/11
- Visual Studio 2022 with Desktop development with C++
- CMake 3.22+
- Internet access for the first configure (CMake downloads JUCE 8.0.6)

From a Developer PowerShell in this folder:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

Build outputs are under `build/DsampleLibrary_artefacts/Release/` (exact subfolders can vary by generator). Look for:
- `Standalone/DsampleLibrary.exe`
- `VST3/DsampleLibrary.vst3`

## Important implementation notes
This is the first source-code foundation, not a finished production sampler:
- The filter, compressor, distortion, slicing, time-stretch, pad-bank integration and actual DAW host routing are UI/architecture placeholders and need implementation.
- “Studio”, “DJ”, “Grain”, “Drums” and “Pads” are destination selections only until the Infinity Hybrid integration API is connected.
- WAV export writes the loaded sample. The Wave destination does not yet render a live processed output bus.
- Slot playback is intentionally simple and is a foundation for later voice management, polyphony, envelopes and sample editing.
- State recalls sample paths, so source files must remain at their saved locations.
- Do not distribute commercially until the audio engine, thread safety, file handling and licensing have been reviewed and tested.

## Integration plan
Keep this as a separate plugin/application. Later, Infinity Hybrid can connect through a documented IPC/API or shared library format without merging the product into the DAW source tree.
