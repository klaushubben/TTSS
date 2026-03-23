# TTSS2 — Text-to-Speech Step Sequencer

AU/Standalone audio plugin for macOS. Uses Apple's AVSpeechSynthesizer to generate speech clips, arranged in a step sequencer triggered by MIDI input.

## Build

```bash
# Configure (first time or after CMake changes)
cmake -B build -DCMAKE_BUILD_TYPE=Release

# Build (parallel)
cmake --build build -j$(sysctl -n hw.ncpu)

# Run standalone for quick iteration
./build/TTSS2_artefacts/Release/Standalone/TTSS2.app/Contents/MacOS/TTSS2

# Install AU for DAW testing
cp -r build/TTSS2_artefacts/Release/AU/TTSS2.component ~/Library/Audio/Plug-Ins/Components/
```

## Architecture

- **PluginProcessor** — Core: manages APVTS params, step configs, sequencer, clip repository, voice pool
- **PluginEditor** — UI shell: step grid (left), speech bubble with TTS controls (right), global controls (bottom)
- **StepConfig** — Per-step data: phrase, voiceId, rate, pitch, volume, trimThreshold, enabled, stepDivision
- **ClipRepository** — Async TTS synthesis with caching by step config hash
- **VoicePool** — Polyphonic playback of cached audio clips (max 32 voices)
- **StepSequencer** — BPM-synced step advancement with per-step note divisions
- **AVSpeechTTSEngine** — Obj-C++ bridge to AVSpeechSynthesizer, worker thread with task queue
- **TTSControlsComponent** — Per-step editing UI (text input, voice selector, sliders)
- **StepGridComponent** — Step grid with face select, numSteps, mute, and per-step timing rows

## Key patterns

- **Per-step editing**: Only one step's rate/pitch/volume/trimThreshold are "live" in APVTS at a time (the selected step). Switching steps saves current APVTS values to the old StepConfig, loads new StepConfig into APVTS. Per-step division params (`stepDivision_N`) are independent — each step has its own APVTS param.
- **buildRuntimeStepConfig()**: Merges stored config with live APVTS values for the selected step. Used at playback time and for synthesis requests.
- **Synthesis debounce**: Text changes trigger a 300ms timer before synthesis to avoid excess TTS calls.
- **MIDI gate**: Note-on starts sequencer, final note-off stops it. Polyphonic note tracking.
- **Thread safety**: SpinLock guards stepConfigs array (accessed from audio + UI threads).

## Parameters (Parameters.h)

Global: numSteps (1-8)
Per-step: stepDivision_N (1/1 through 1/16 including triplets), rate, pitch, volume, trimThreshold, stepEnabled_N
maxSteps = 8

## Assets

SVGs in `assets/` — compiled via `juce_add_binary_data`. Speech bubble background + carat, Next/Next_grey arrows (used in numSteps row and timing row), speaker icons for mute row.

## Reference materials

- `REFERENCE/voices.csv` — Comprehensive macOS TTS voice database with identifiers, availability, emoji associations
- `REFERENCE/TTSS layout grab.png` — Layout design reference (from Illustrator)
- `REFERENCE/emoji matrix.png` — Emoji exploration for step button states

## Notes

- LSP may show "juce not found" errors — these are false; build works fine
- Version auto-increments patch number on source changes (AutoVersion CMake target)
- macOS deployment target: 12.0 (arm64 + x86_64 universal)
