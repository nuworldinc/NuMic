# NuMic v1.0.0 — Duke Spec Implementation Map

Every spec item from Duke's mic research (`research--high-end-microphone-specs.md`)
and preamp spec (`preamp-section--feasibility-and-spec.md`), mapped to code.
Build: Victor (Design, coding), Dec 8, 2026. Duke verifies independently.

## Chain (locked order)

Mic Model → PREAMP → Proximity / High Pass / Low Pass / Pad → Width → Output.
Implemented in `NuMicProcessor::processBlock` in exactly that order
(`Source/PluginProcessor.cpp`).

## Mic models (OFF + 8)

`Source/MicModels.h` — `micFlavors()` table + `makeModelCoefficients()`.

Each flavor = biquad cascade (low shelf 200 Hz Q0.707, peak 500 Hz Q0.9,
peak 1 kHz Q0.9, peak 3 kHz Q0.9, peak 6 kHz Q0.8, high shelf 10 kHz Q0.707),
gains dB [LS, P500, P1k, P3k, P6k, HS]:

| Flavor | Gains dB | Harmonics | Proximity | Default width |
|---|---|---|---|---|
| Nu47 | [2.0, 0.5, 1.5, 1.0, 0.0, -1.5] | 0.35 | 1.00 | 35 |
| Nu800 | [0.0, 0.0, 0.0, 1.0, 2.0, 3.5] | 0.12 | 0.70 | 45 |
| Nu251 | [1.5, 0.0, 0.5, 0.5, 1.5, 2.0] | 0.25 | 0.85 | 40 |
| Nu87 | [0.0, 0.0, 0.0, 1.5, 0.5, 0.5] | 0.03 | 0.70 | 25 |
| Nu67 | [0.5, 0.0, 0.5, 0.0, -0.5, -2.0] | 0.20 | 0.80 | 30 |
| Nu149 | [2.0, 0.0, 0.5, 1.0, 1.0, 2.0] | 0.18 | 0.90 | 40 |
| Nu12 | [2.0, 1.0, 0.5, 0.0, 1.0, -1.0] | 0.30 | 1.00 | 35 |
| Nu5047 | [0.3, 0.0, 0.0, 0.0, 0.0, 0.3] | 0.06 | 0.60 | 30 |

- OFF (index 0): model stage skipped entirely — no EQ, no harmonics.
- Harmonic character: `saturateModel()` — tanh soft saturation blended by the
  flavor amount plus a small even-order asymmetry term.
- The model EQ + harmonics run inside a 2x oversampler
  (`juce::dsp::Oversampling`, half-band polyphase IIR) as the alias guard;
  EQ coefficients are designed at the oversampled rate.
- RESPONSE display: `modelResponseMagnitude()` in MicModels.h computes the
  product of the actual coefficient magnitudes — the same coefficient maker
  the processor uses — drawn by the editor.

## PREAMP (spec file authoritative)

`processBlock`, preamp block; parameters in `createParameterLayout()`.

- GAIN: `preampGain`, −12…+36 dB, 0.1 dB steps, default 0 — clean digital gain.
- DRIVE: `preampDrive`, 0–100%, default 0. Level-compensated saturation
  (tanh curves normalised to ~unity small-signal gain) in `saturatePreamp()`,
  inside the same 2x oversampler as the model harmonics.
- Colors (`preampColor`): CLEAN (no harmonics; soft clip guard only above
  0.85 FS), TUBE WARM (soft even-order-leaning tanh, k = 1+4·drive),
  IRON (firmer tanh, k = 1+8·drive, plus a 300 Hz low shelf of up to
  +1.5 dB × drive for low-mid weight — `ironShelf` filters).
- AUTO (`autoMatch`, ON by default): adds the per-flavor offset from the
  spec table — Nu47 +0.2, Nu800 0.0, Nu251 +3.4, Nu87 −1.0, Nu67 +0.4,
  Nu149 −5.5, Nu12 +8.0, Nu5047 −3.0 dB (OFF: 0). Stored as
  `MicFlavor::autoOffsetDb`. The mic-model stage itself imposes the real
  mic's raw sensitivity (gain = −offset: Nu12 quiet, Nu149 hot), so AUTO's
  +offset in the preamp is the compensation that level-matches the flavors;
  with AUTO off the true level differences are heard, per the spec ("turning
  AUTO off returns every flavor to raw"). Verified by NuMicTest: Nu12 vs
  Nu149 RMS within 1.5 dB with AUTO on, ≥4 dB apart with AUTO off.
- BYPASS (`preampBypass`): when on, gain + drive/color + AUTO offset are all
  skipped together (true bypass of the section); parameter values are
  untouched, so flipping it off restores the section exactly. The editor dims
  the section (alpha 0.35) while bypassed; the BYPASS button stays lit.

## Filter row

- PROXIMITY (`proximity`, 0–100%, default 50): low shelf at 180 Hz,
  gain = percent × +6 dB × flavor proximity strength (`proximityFilters`).
- HIGH PASS (`highPass`, 20–300 Hz, default 20): 2nd-order (12 dB/oct)
  high-pass, Q 0.707.
- LOW PASS (`lowPass`, 4–20 kHz, default 20 kHz): 2nd-order low-pass, Q 0.707.
- PAD (`pad` choice): 0 / −10 / −20 dB gain trim after the filters.

## Width

- MONO/STEREO (`stereoMode`, default STEREO) + WIDTH (`width`, 0–100%).
- Method (honest): mid/side spread — the side signal is generated from the
  mono mid by a two-stage allpass decorrelator (`AllpassPair`), then
  L = mid + width·side, R = mid − width·side. This is a spread effect, not
  true two-capsule stereo (see build notes).
- MONO forces L = R = mid exactly.
- Default-width rule: `applyFlavorWidthDefault()` runs on flavor change and
  sets Width to the flavor default ONLY while `widthTouched` is false. The
  flag is set by the editor's Width drag start and by the processor's own
  detector (any width value that differs from the last auto-set value).
  `widthTouched` persists in the plugin state.
- Width visual: `widthVisual` atomic = smoothed RMS(side)/RMS(total) of the
  output, read by the editor's gold WIDTH field.

## Output

- OUTPUT GAIN (`outputGain`, −24…+24 dB, default 0).
- L/R peak meters: `peakLevels` atomics store each block's post-gain peak;
  the editor decays and draws them.

## Editor

`Source/PluginEditor.*` — 1100×760, black panels, gold knobs/lettering,
"NuMic by Nu Legacy" in gold serif. Mic picture drawn as vector art per
flavor with a gold Nu badge (`drawMic`); WIDTH gold field under the mic
(`drawWidthDisplay`); OFF+8 selector buttons; RESPONSE curve; PREAMP section
(GAIN/DRIVE knobs, CLEAN/TUBE WARM/IRON radio buttons, AUTO toggle, BYPASS
toggle with section dimming); filter row; MONO/STEREO buttons; OUTPUT gain +
L/R meters. All controls bound via APVTS attachments (choice params driven
by radio-button groups, the NuVox pattern).

## Tests

`Tests/TestMain.cpp` (NuMicTest) and `Tests/RenderMain.cpp` (NuMicRender) —
see the test output in Victor-Build-Notes.md for the actual assertions run.
