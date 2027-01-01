<img width="2128" height="1468" alt="QascadeNotes - frog theme" src="https://github.com/user-attachments/assets/b72658e4-4eff-4f01-afc9-6b6c309e2f32" />


# OpenthesiaQt

A prototype / MVP clone of Openthesia built with **C++17, Qt6 Widgets** and a `QGraphicsView` scene made of
custom `QGraphicsItem` classes (`PianoKeyItem`, `KeyboardItem`, `NoteItem`). It is cross-platform (developed on Linux).

## Features

- Open a `.mid` file and watch the notes fall onto an 88-key piano (tempo changes supported)
- Play / pause / stop / seek / speed (0.25x–2x)
- SoundFont (`.sf2`) audio through TinySoundFont + miniaudio
- **Play mode**: live MIDI input (RtMidi) or click the keys with the mouse; notes rise as you hold them
- **Record** a Play mode performance and export it as a `.mid` file
- Settings: background / left / right hand colours, note roundness, fall speed, direction (keyboard on top), SoundFont

Not included (compared with the C# app): learning mode, glow effects, video recording, VST plugins, themes.
Hands are separated by pitch (below C4 = left hand colour).

## Build

Requirements: CMake ≥ 3.16, a C++17 compiler, Qt6 (Widgets, optionally Test), and on Linux the ALSA development
headers (`libasound2-dev`). RtMidi, TinySoundFont and miniaudio are vendored in `third_party/`.

```sh
cmake -S . -B build
cmake --build build -j
./build/OpenthesiaQt [file.mid]
```

Run the tests (headless): `QT_QPA_PLATFORM=offscreen ./build/tst_openthesia`

## SoundFonts

Place `.sf2` files in a `SoundFonts/` folder next to the executable (or the working directory), or choose one in
Settings. If none is configured the app falls back to common system locations such as `/usr/share/sounds/sf2`.

## Layout

| File | Purpose |
|---|---|
| `src/MidiFile.*` | Standard MIDI File parser (tempo map) and writer |
| `src/Transport.h` | Playback clock (play/pause/seek/speed) |
| `src/PianoScene.*`, `PianoItems.*`, `PianoView.*` | QGraphics scene, items and view |
| `src/SynthEngine.*` | TinySoundFont synth + miniaudio output |
| `src/MidiInput.*`, `MidiRecorder.h` | Live input and recording |
| `src/MainWindow.*`, `SettingsDialog.*` | UI |
