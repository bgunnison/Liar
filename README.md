# Liar

Eight-oscillator drone synthesizer for Windows VST3 hosts. The UI and build foundation follow OverFilter. The voice section is inspired by the LYRA-8, with independent controls and an unrestricted modulation matrix. This is an original digital implementation, not a circuit-identical emulation or an official SOMA product.

Select oscillator **1–8** to edit **TUNE**, **FINE TUNE**, **LOUD**, **WAVE**, **MOD**, **PAN**, **ATTACK**, and **DECAY**. The selected oscillator button is green. A green **E** keeps that oscillator continuously enabled. With E off, the MIDI note assigned in the box below it triggers the oscillator: Attack fades in, the voice stays on while held, and Decay fades out after note-off. **M** mutes the complete output. New instances start with all eight E buttons off and every Loud at **0 dB**.

- **TUNE:** logarithmic 60 Hz–10 kHz base frequency. Type an exact value such as `110 Hz` or `2.5 kHz` in the value box.
- **FINE TUNE:** ±100 cents, centered at zero. Type values such as `-12.3 ct` for exact offsets. The frequency shown above each E button includes fine tuning; the final base frequency stays within 60 Hz–10 kHz.
- **LOUD:** −60 to 0 dB, with silence at the minimum. Loud also affects the voice's modulation output. The eight voices share fixed summing headroom.
- **WAVE:** continuous **sine → triangle → square** morph: sine at **0%**, triangle at **50%**, square at **100%**. Intermediate positions blend the neighboring shapes, aligned in phase.
- **MOD:** this oscillator's outgoing audio-rate frequency-modulation depth. It affects enabled routes in this oscillator's matrix column. Maximum send is 2 kHz of frequency deviation; the control uses a curved response for fine adjustment at low amounts.
- **PAN:** constant-power stereo position. Type `50% L`, `Center`, or `50% R` for exact positions. Modulation is tapped before panning.
- **ATTACK / DECAY:** separate per-oscillator MIDI fade times, 1 ms–10 s. Defaults are 10 ms attack and 250 ms decay. Type `25 ms` or `0.5 s` for exact values. Decay starts when the last matching held note is released. Repeated notes restart attack from the current envelope level to avoid abrupt cuts. These controls do not fade a manually enabled E drone.

Default MIDI trigger notes, in oscillator order: **A2, B2, C2, D2, E2, F2, G2, A3**. Note boxes accept names such as `C#3` or `Bb2`, or MIDI numbers 0–127. Naming follows Live: **C3 = MIDI 60**, so A2 = 57. Notes trigger the assigned oscillators without changing their tuning. MIDI on any of the 16 channels is accepted; overlapping notes are tracked until their matching note-offs. Transport stop releases MIDI-held voices, while E drones keep sounding.

The matrix is **column output → row input**. For example, column **2**, row **5** sends oscillator 2 into oscillator 5's frequency. Any number of cells can be enabled, including diagonal cells for self-modulation and reciprocal cells for feedback loops. The source must be sounding through E or MIDI, with Loud above minimum and Mod above zero. The destination must be sounding to hear its result. Start with low Mod levels and increase gradually.

There are no LFO, delay, drive, wet/dry, tuning-mode, or spread controls. All 80 voice settings, 64 routing switches, and output mute are automatable and saved with the host project. Selecting a different oscillator does not redirect existing automation. Existing parameter IDs are preserved; v0.1 patches load with zero fine offset and the default note/envelope settings for the newly added controls. Switching voices/routes, moving sliders and muting use short ramps. The DSP uses 4× oversampling, band-limited waveform corrections, a stereo anti-alias filter, and 0.5 Hz DC removal to preserve low-frequency square-wave plateaus, with 24 samples of reported latency. Feedback loops read one previous internal sample consistently to avoid oscillator-order dependence.

## Build

Use Visual Studio 2022 C++ tools, CMake 3.25+, and the existing local Steinberg VST3 SDK checkout:

```powershell
$env:VST3_SDK_ROOT = 'C:\projects\ableplugs\vst3sdk'
.\build.ps1
```

This builds and tests Debug and Release. The bundle is `build/VST3/Release/Liar.vst3`; the separate debug identity is `build/VST3/Debug/Liar.vst3` (listed as Debug Liar). Regenerate the UI with `python tools/generate_ui.py`; make a download ZIP with `powershell -File tools/release.ps1`.

After building, run `deploy.bat` to install both configurations into `C:\ProgramData\vstplugins`, matching OverFilter's deployment folder. They install as `DebugLiar.vst3` and `Liar.vst3`. Close hosts using either plugin before replacing it, then rescan your host if needed.

Alternatively, install the complete `Liar.vst3` directory into your normal VST3 folder. Add it as an instrument on a MIDI track. Use E for drones or play the assigned notes on that track. No input audio or second track is required.

## References

The supplied `lyra-8-explained-loopop-transcript.txt` and [SOMA's LYRA-8 manual](https://somasynths.com/wp-content/uploads/2020/11/LYRA-8_manual_Eng_V2_1.pdf) inform the triangle/square morph and sounding-voice cross-modulation behavior. No recording, performance, factory patch, or musical passage from the reference is included.
