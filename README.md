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
- WAV export for the selected slot.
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
- The filter, compressor, distortion, slicing, time-stretch, granular engine, pad-bank integration and actual DAW host routing are UI/architecture placeholders and need implementation.
- “Studio”, “DJ”, “Grain”, “Drums” and “Pads” are destination selections only until the Infinity Hybrid integration API is connected.
- WAV export writes the loaded sample. The Wave destination does not yet render a live processed output bus.
- Slot playback is intentionally simple and is a foundation for later voice management, polyphony, envelopes and sample editing.
- State recalls sample paths, so source files must remain at their saved locations.
- Do not distribute commercially until the audio engine, thread safety, file handling and licensing have been reviewed and tested.

## Integration plan
Keep this as a separate plugin/application. Later, Infinity Hybrid can connect through a documented IPC/API or shared library format without merging the product into the DAW source tree.
