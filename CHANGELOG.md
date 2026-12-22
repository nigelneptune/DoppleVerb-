# Changelog

## v0.1.0

First version.

- 480L-inspired reverb: five algorithms, 8-line modulated tank, separate bass decay, length-compensated damping, attack shaping.
- Doppel stage on the wet signal: three sweep shapes, five L/R motions, distance, wet routing, and two reverse modes.
- Pre-Delay, Attack, Decay, Mod Rate and Doppler Rate in absolute time or tempo divisions, including odd ones such as 1/5, 1/7 and 1/28.
- Separate Randomize Reverb / Doppler / DoppelVerb with undo, redo and per-control locks.
- Suite features: typed values on every readout, right-click menus, MIDI Learn, A/B, six skins (Hardware Edition by default), UI scaling, About.

### Changes to shared suite code

`InlineValueEditor` (from Photon 333 v0.1.2) gained optional hooks and L / C / R parsing. Existing uses behave as before, so the file can be copied back to the other plugins.

### State

State version 1. Parameter version hint 1.
