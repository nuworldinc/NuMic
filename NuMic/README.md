# NuMic v1.0.0

Mic-modeling VST3 + Standalone plugin by NuWorld Inc ("NuMic by Nu Legacy").
Eight modeled microphone flavors (plus OFF), a preamp section with AUTO
level-matching, proximity / high-pass / low-pass / pad, stereo width, and
output gain with meters.

## Build (Linux / macOS)

JUCE 8.0.4 must sit beside this folder (`../JUCE`) or be passed with
`-DJUCE_DIR=...`:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Targets: `NuMic_VST3`, `NuMic_Standalone`, plus the console tools
`NuMicTest` (spec verification harness) and `NuMicRender` (offline WAV
renderer: `NuMicRender in.wav out.wav Nu47 drive=25 color=TUBEWARM auto=on`).

## Build (Windows)

See `build-windows.ps1` (Visual Studio 2022) or the GitHub Actions workflow
in `.github/workflows/build-windows.yml`, which clones JUCE 8.0.4 beside the
NuMic folder, runs the script, and uploads `NuMic.vst3` + `NuMic.exe`.
Install the VST3 by copying the whole `NuMic.vst3` folder to
`C:\Program Files\Common Files\VST3`.

Repo layout expected by the workflow: the repository root contains the
`NuMic/` folder (this tree) and JUCE is cloned beside it as `JUCE/`.

## Honest limits (v1)

- Width is a mono-to-stereo spread effect (allpass-decorrelated side
  signal), not true dual-capsule stereo — a mono recording has no real
  second capsule to recover.
- The mic pictures on the face are clean vector drawings, not photographs
  or the AI mockup art.
- The plug-in preamp works on an already-recorded take: it adds clean gain,
  level-matching and color, but cannot undo noise captured at the session.
