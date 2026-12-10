# GYO Audio Editor

Turns a WAV from anywhere into a clip the audio Module plays, writes it into a
product's content root and registers it as a `sound` in one of that root's
catalogs, so the game loads it by id. One executable has the window (trim,
gain, preview, export) and the command line (`info`, `convert`).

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
  dB, "0 dB".
- **Preview**: Play (or Space, unless a text field has the typing) plays the
  trimmed clip with the gain, exactly the bytes Export writes. Stop. The
  preview volume changes only what you hear. Without an audio device the editor
  runs and says the preview is silent.
- **Export**: the content root (Browse...), the catalog a new id goes to (the
  catalogs `content.json` lists), the id and the clip's path. "Export and
  register" is `convert` with the trim and gain (the rules below).
- **Closing** with changes not saved to the project file asks first.

A project file (`.json`, version 2) keeps the source path, the content root,
the catalog, the id, the clip path, the trim and the gain; paths as you chose
them. It is not saved inside the content root, which holds only what the game
loads.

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
gyo_audio_editor convert source.wav --content assets/<product> \
    --id <product>.audio.reload --path audio/reload.wav [--catalog <catalog>]
```

- `--content` is the folder that holds `content.json`. `--path` is the clip's
  path under it, `/` separated and ending in `.wav`. `--catalog` is a catalog as
  `content.json` lists it (for example `asset_catalog.json`).
- Input: RIFF/WAVE, integer PCM of 8, 16, 24 or 32 bits or 32-bit float, 1 or 2
  channels, any sample rate.
- Output: the audio Module's clip format (48000 Hz, PCM16), the source's
  channel count. Resampling is that of
  `docs/architecture/plans/audio/scripts/convert_wav.py`; the dither is seeded
  by the asset id, so one source and id always give the same bytes.
- Registration:
  - An id not registered yet gets a new line after the last entry of the
    catalog `--catalog` names, or of the first catalog `content.json` lists.
  - An id already registered keeps its catalog: only the value of its `path`
    changes, and its other members and every other byte stay. Naming another
    catalog for it is refused.
  - Refused: an id outside `a-z`, `0-9`, `.`, `_`, `-` (1 to 128 characters),
    an id registered with another type, a path registered under another id in
    any catalog, and anything the catalog's rules refuse across the whole
    content root. Nothing is written when a registration is refused.
  - When an entry's path changes, the old file is reported, not deleted.
- The new line keeps the catalog's line ending (CRLF or LF) and indentation.
- The source is only read. A clip path that is the source, `content.json`, a
  catalog or another registered asset's file (as the file system resolves it, so
  `Audio/Shot.wav` is `audio/shot.wav` on macOS and Windows) is refused. Keep
  sources outside the content root.

Exit status: 0 done, 2 usage, 3 a file could not be read or written, 4 an
invalid WAV, content root or registration.
