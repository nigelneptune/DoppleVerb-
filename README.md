# DoppelVerb v0.1.0

**Neptune Precision AudioWare** · [splitstems.com](https://www.splitstems.com) · [scribesim.co.uk](https://scribesim.co.uk) · [soundcloud.com/nigelneptune](https://soundcloud.com/nigelneptune)

A lush, modulated reverb with a true Doppler and reverse stage on the wet signal. VST3 and Standalone (Windows), VST3 and AU (macOS).

The reverb is an original Neptune engine *inspired by* the character of the Lexicon 480L. It contains no Lexicon code, coefficients or presets, and isn't affiliated with Lexicon or Harman.

## Signal flow

```
in ─┬──────────────────────────── dry (never touched by the Doppler) ───────────┐
    └ low/high cut ─ pre-delay ─┬─ early reflections ─┐                          │
                                └─ diffuser ─ attack ─ 8-line tank ─┐            │
                                                      wet route ─ DOPPEL ─ trim ─┴─ mix ─ gain ─ ceiling ─ out
```

## Controls

| Section | Controls |
|---|---|
| Reverb engine | Algorithm (Random Hall, Hall, Plate, Chamber, Room), Size, Diffusion, Early, Damping, Bass Decay, Crossover |
| Time | Pre-Delay, Attack (how long the tail takes to build), Decay (RT60) |
| Tank modulation | Mod Rate, Mod Depth |
| Wet tone | Low Cut, High Cut, Width |
| Doppel stage | On, Depth (peak pitch drop), Rate, Shape (Fly-By, Sine, Siren), L/R Motion, Width, Distance, Reverse (Off, Sweep, Audio), Wet Route (Full Wet, Tail Only, Early Only), Mix |
| Output | Dry/Wet, Wet Trim, Wet Balance, Output, Boost, Limiter, Ceiling |

**Time or tempo.** Pre-Delay, Attack, Decay, Mod Rate and Doppler Rate each have a **SYNC** key and a **STR / T / D** key. Or just type: `1/28`, `1/8T` or `2 bars` switches to sync; `250 ms` switches back.

**Reverse.** *Sweep* runs the pitch and L/R motion backwards. *Audio* also plays the wet signal itself backwards, one cycle at a time (2 s at most).

**Typed values.** Double-click any readout. `3` = 3 dB, `2.5k` = 2500 Hz, `L 30` = 30 % left. Enter sets it, Esc cancels, and the keyboard goes straight back to the DAW.

**Randomize.** Reverb, Doppler and DoppelVerb roll separately, each with undo and redo (64 steps). Mix and output settings never change. Right-click a control and choose **Lock** to protect it.

**Right-click** a control for MIDI Learn, lock and reset; right-click the panel for boost, UI scale, skins, presets, A/B and About.

## Good to know

- `1/N` always means a whole note divided by N: `1/28` is 71.43 ms at 120 BPM. Only the *bars* divisions follow the time signature.
- Very slow, deep sweeps are limited to 2 s of delay movement, so at long cycles the real pitch shift is smaller than Depth. The display shows the actual shift.
- Doppler movement delays the wet signal by up to the length of the sweep. The dry signal has zero latency.
- The internal tempo is used only when the host doesn't provide one.

## Build

CMake 3.22+ and Visual Studio 2022 **with a Windows 10/11 SDK**, or Xcode 14+. JUCE 8.0.4 is downloaded automatically. Use a short folder path on Windows.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

Every push builds and tests on GitHub Actions; see [docs/PACKAGING.md](docs/PACKAGING.md).

## Layout

```
Source/
  Parameters.*        parameter IDs, ranges, division parsing (IDs are permanent)
  PluginProcessor.*   host sync, routing, MIDI Learn, A/B, state
  PluginEditor.*      panel, menus, scaling
  Randomizer.*        musical ranges, locks, undo/redo
  Presets.*           Init + 10 factory presets
  dsp/                Timing, ReverbEngine, DopplerEngine, OutputStage (no JUCE)
  gui/                InlineValueEditor and Skins (shared suite code), Widgets, About
Tests/                engine tests and whole-plugin tests
```
