# TTSS2 — Text-to-Speech Voice Grid Instrument

AU/Standalone audio plugin for macOS. Uses Apple's `AVSpeechSynthesizer` to generate cached speech clips, triggered per voice by MIDI note.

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

- **PluginProcessor** — Core runtime: APVTS parameters, per-voice `StepConfig` state, voice selection/grouping, clip repository, voice pool, limiter
- **PluginEditor** — UI shell: cloud speech area above, 8-voice grid below
- **StepConfig** — Per-voice state: `phrase`, `voiceId`, `rate`, `pitch`, `trimMs`, `enabled`, `midiNote`, `retrigger`
- **ClipRepository** — Async TTS synthesis and cache keyed by `(phrase, voiceId, rate, pitch)`
- **VoicePool** — Polyphonic playback of cached clips, render-time per-voice gain, active-voice tracking
- **AVSpeechTTSEngine** — Obj-C++ bridge to `AVSpeechSynthesizer`, background worker queue, cancellable in-flight synthesis
- **TTSControlsComponent** — Selected-voice editor UI: phrase, voice selector, generate button, rate/pitch/trim sliders
- **VoiceGridComponent** — 8-voice grid UI: selection/grouping, mute, per-voice volume, MIDI note assignment, retrigger mode, playback/rendering status

## Current interaction model

- **MIDI-triggered voices**: each of the 8 voices is triggered by its assigned MIDI note, not by a transport sequencer
- **Nullable selection**: selecting a voice loads its synth settings into the shared APVTS controls; deselecting enters playback-display mode
- **Grouped editing**: shift-click in the voice grid adds voices to the edit group; rate/pitch/trim and voice selection apply to the current group
- **Per-voice phrase**: phrase text is not group-synced; it stays individual to each voice
- **Retrigger vs layer**:
  - `retrigger = true`: new note restarts that voice's clip
  - `retrigger = false`: new note layers another playback voice

## Key patterns

- **Selected-voice APVTS swapping**: only the selected voice's `rate`, `pitch`, and `trimMs` are live in APVTS. Switching selection saves current values back into `StepConfig`, then loads the newly selected voice's values.
- **Grouped parameter sync**: `syncGroupedVoices()` pushes live APVTS values into every currently grouped voice.
- **Runtime config resolution**: `buildRuntimeStepConfig()` merges stored `StepConfig` state with live APVTS values for the selected voice.
- **Per-voice render gain**: `voiceVolume_N` is applied during playback in `VoicePool`; volume is not baked into synthesis or cache keys.
- **Phrase synthesis debounce**: phrase edits trigger a 300ms debounce timer before regeneration.
- **Cache reuse**: clips are shared across voices when phrase/voice/rate/pitch match.

## Threading and safety

- `stepConfigs` is protected by `stepConfigLock`
- `voices` is published through a copy-return API under `voicesLock`
- `VoicePool` owns playback lifetime and publishes an atomic active-step bitmask for UI state
- UI playback indicators are based on actual active voices, not MIDI-held state
- Retrigger stop logic validates that a saved playback slot still belongs to the same voice before stopping it
- `AVSpeechTTSEngine::cancelSynthesis()` clears queued work and stops the current synthesizer if synthesis is in flight

## Parameters (`Source/Parameters.h`)

Shared selected-voice parameters:
- `rate`
- `pitch`
- `trimMs`

Per-voice parameters (`N = 0..7`):
- `voiceVolume_N`
- `voiceMidiNote_N`
- `voiceRetrigger_N`
- `stepEnabled_N`

Constant:
- `maxSteps = 8`

## UI structure

Window: **600×780px**. Split at y=380: cloud area above, voice grid below.

- **Top / cloud area** (y 0–380): `TTSControlsComponent` — selected-voice controls or playback label when nothing is selected
- **Bottom / grid area** (y 380+): `VoiceGridComponent` — rows top to bottom:
  - Face row (emoji state, selection/grouping)
  - Mute row
  - Volume sliders (vertical, per-voice)
  - MIDI note up/down controls
  - Retrigger/layer toggle row

Background layers in `PluginEditor::paint()` (bottom to top):
1. `gridpaper_bg.png` — tiled across full window
2. `under_cloud@2x.png` — drawn at 0.5×, bottom-anchored at y=380
3. `lilbubbles@2x.png` — drawn at 0.5×, centred on selected voice column (only when a voice is selected)
4. `params_bg@2x.png` — drawn at 0.5×, top-left origin, full overlay
5. `voices_bg@2x.png` — drawn at 0.5×, centred horizontally in the lower half

Timer rates: `VoiceGridComponent` at 30 Hz; `TTSControlsComponent` and `PluginEditor` at 15 Hz.

## Accessibility notes

- `TTSControlsComponent` uses real JUCE controls for the editable area, so the phrase field, combo box, and button are in a better place for accessibility than custom-painted equivalents
- `VoiceGridComponent` is still heavily custom-painted; note names, state faces, and several visual indicators are drawn in `paint()`, which means accessibility exposure is currently limited
- If accessibility becomes a priority, the first place to improve is the lower voice grid by exposing more of its state through real components or explicit accessibility handlers

## Assets

UI assets compiled via `juce_add_binary_data` in `CMakeLists.txt`. All current assets are `@2x` PNGs drawn at `0.5×` in code. BinaryData name: drop `@`, keep `2x`, append `_png` (e.g. `under_cloud@2x.png` → `BinaryData::under_cloud2x_png`).

- `assets/v3/gridpaper_bg.png` — tiled background (only v3 asset still in use)
- `assets/v6/under_cloud@2x.png` — cloud shape behind top controls
- `assets/v6/lilbubbles@2x.png` — thought bubble floating over selected voice
- `assets/v6/params_bg@2x.png` — full-window parameter area overlay
- `assets/v6/voices_bg@2x.png` — background panel behind voice grid
- `assets/v6/unmuted@2x.png` / `mutedmonkey@2x.png` — mute row icons
- `assets/v6/up@2x.png` / `down@2x.png` — MIDI note increment buttons
- `assets/v6/generate_enabled@2x.png` / `generate_disabled@2x.png` — generate button states
- `assets/v6/layers@2x.png` / `retrig@2x.png` — retrigger mode toggle icons

`assets/v4/` and `assets/v5/` are SVG iteration artifacts — not compiled.

## Build and packaging notes

- Version auto-increments patch number on source changes via the `AutoVersion` CMake target
- macOS deployment target: 12.0
- Architectures: `arm64;x86_64`
- AU installer/signing is behind `TTSS2_BUILD_INSTALLER`
- Default build formats: `AU` and `Standalone`

## Reference materials

- `REFERENCE/voices.csv` — macOS TTS voice identifiers / availability
- `REFERENCE/TTSS layout grab.png` — layout reference
- `REFERENCE/emoji matrix.png` — emoji exploration for voice states

## Notes

- LSP may show JUCE include resolution issues even when the project builds correctly
- This repo is currently optimized for rapid UI iteration around the voice-grid instrument workflow
