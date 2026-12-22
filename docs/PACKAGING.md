# Release packaging

## Identity (permanent)

| | |
|---|---|
| Product / vendor | DoppelVerb / Neptune Precision AudioWare |
| Manufacturer / plugin code | `Nptn` / `DpVb` |
| AU type | `aumf` (effect with MIDI input, as SynchroDoppler 5050) |
| Bundle ID | `com.neptuneprecision.doppelverb` |
| State tag | `DOPPELVERB`, `stateVersion="1"` |
| User presets | `Documents/Neptune DoppelVerb/User Presets/*.doppelverb` |

## Rules for future versions

1. Never rename, reorder or re-range a parameter ID. Append new ones with a higher version hint.
2. Never add entries to an existing choice list, including the division list: it shifts recorded automation. Add a new parameter instead.
3. Append skins and factory presets at the end; their index is saved.
4. If the meaning of saved data changes, raise `kStateVersion` and migrate in `setStateInformation`.

## Releasing

1. Update the version in `CMakeLists.txt` and `kVersion` in `Source/Parameters.h`, and the changelog.
2. Push to `main` and wait for a green run. It runs both test programs, pluginval at strictness 8 and `auval -strict`.
3. Look at the skin and About pictures in the run's **reports** download.
4. Tag it, for example `v0.1.0`. Each platform is attached as soon as its own checks pass:
   - `DoppelVerb-v0.1.0-Windows-VST3.zip` (VST3 folder, standalone .exe, docs)
   - `DoppelVerb-v0.1.0-macOS-AU-VST3.zip` (universal AU and VST3, docs)

## Before a public release

- **Windows:** the build is unsigned, so SmartScreen may warn. Signing needs a code-signing certificate.
- **macOS:** the download isn't notarized. That needs an Apple Developer ID.
- **JUCE:** check that your JUCE licence covers how you distribute it.
- **DAW check:** automation recall, A/B, typing a value and then using the DAW's own shortcuts, and MIDI Learn.
