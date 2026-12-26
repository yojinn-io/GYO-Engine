# GYO Audio Editor

Turns a WAV from anywhere into a clip the audio Module plays and writes it to a
file. One executable has the window (trim, gain, preview, export) and the
command line (`info`, `convert`). Bringing the clip into a game's content
(copying it to its path and registering it as a `sound`) is AssetBuilder's
`import` (`tools/asset_builder/README.md`).

## Build

```sh
cmake --preset dev -B build/target/_build/audio -DGYO_GAMES= -DGYO_TOOLS=audio_editor -DBUILD_TESTING=ON
cmake --build build/target/_build/audio --target gyo_audio_editor
```

The default variant is `gui` (window and command line), the tool released in the
toolchain package (`release=true` in `config/tools.csv`); the executable is
`build/target/toolchain/bin/gyo_audio_editor`. `-DGYO_TOOLS=audio_editor:cli`
builds the command line alone, without a window, SDL or Dear ImGui.

## Window

```sh
gyo_audio_editor                       # an empty editor
gyo_audio_editor source.wav            # a source WAV
gyo_audio_editor shot.audio.json       # a project (a path ending in .json)
```

- **File**: Open WAV, Open Project, Save Project, Save Project As, Quit. The
  files are chosen in the system's dialog. While one is open the editor waits
  for it; "Stop waiting" lets a dialog that never answers go.
- **Source**: the WAV's rate, sample format, channels, length and peak.
- **Waveform**: one lane per channel, drawn with the gain, red where it passes
  full scale. Left click sets the trim start, right click the trim end; outside
  the trim is dimmed. The white line is the preview's playhead.
- **Edit**: trim start and end in frames, "Whole source"; gain from -60 to +24
  dB, "0 dB". A trim or gain outside these is refused (the sliders stay within
  them).
- **Preview**: Play (or Space, unless a text field has the typing) plays the
  trimmed clip with the gain, exactly the bytes Export writes. Stop. The
  preview volume changes only what you hear. Without an audio device the editor
  runs and says the preview is silent.
- **Export**: "Export..." chooses the clip's file in the system's dialog and
  writes it; "Export again" writes the same file. It is `convert` with the trim
  and gain (the rules below).
- **Closing** with changes not saved to the project file asks first.

A project file (`.json`, version 3) keeps the source path, the output file,
the trim and the gain; paths as you chose them. A version 2 file (a content
root, a catalog, an id and a path) opens with its output where version 2 wrote
the clip (the content root joined with the path); its catalog and id are
dropped, the editor says so once, and saving writes version 3.

### First open (unsigned builds)

The toolchain package is not signed.

- **macOS**: the first time, Control-click (or right-click) the executable in
  Finder and choose Open, then Open again. On recent macOS, if no Open button is
  shown, open System Settings > Privacy & Security and choose "Open Anyway"
  under the message about `gyo_audio_editor`. From Terminal,
  `xattr -d com.apple.quarantine gyo_audio_editor` does the same for one file.
- **Windows**: SmartScreen may say "Windows protected your PC": choose "More
  info", then "Run anyway". The executable is a console program: started from
  Explorer it opens a console window next to the editor, where its messages go.
- **Linux**: `chmod +x gyo_audio_editor` if the archive lost the executable
  bit. The window needs a display (X11 or Wayland); the commands do not.

## Command line

```sh
gyo_audio_editor info source.wav
gyo_audio_editor convert source.wav --output clip.wav
```

- Input: RIFF/WAVE, integer PCM of 8, 16, 24 or 32 bits or 32-bit float, 1 or 2
  channels, any sample rate.
- Output: the audio Module's clip format (48000 Hz, PCM16), the source's
  channel count. Resampling is that of
  `docs/architecture/plans/audio/scripts/convert_wav.py`; the dither is seeded
  by the output's file name, so one source and file name always give the same
  bytes, wherever the file is written.
- The source is only read. An output not ending in `.wav`, or that is the
  source (as the file system resolves it), is refused.
- To use the clip in a game:
  `gyo_asset_builder import --content assets/<product> --file clip.wav --path audio/reload.wav --id <product>.audio.reload --type sound`.

Exit status: 0 done, 2 usage, 3 a file could not be read or written, 4 an
invalid WAV or output.
