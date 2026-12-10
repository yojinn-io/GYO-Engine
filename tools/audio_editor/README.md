# GYO Audio Editor

Turns a WAV from anywhere into a clip the audio Module plays, writes it into a
product's content root and registers it as a `sound` in one of that root's
catalogs, so the game loads it by id. This first part is the command line
(`info`, `convert`); the window (trim, gain, preview, export) comes with T1b of
the tools port (`docs/architecture/target/v2/tools-port-declaration.zh-Hant.md`).

## Build

```sh
cmake --preset dev -B build/target/_build/audio -DGYO_GAMES= -DGYO_TOOLS=audio_editor -DBUILD_TESTING=ON
cmake --build build/target/_build/audio --target gyo_audio_editor
```

The tool is local (`release=false` in `config/tools.csv`); the executable is
`build/target/_tools/audio_editor/bin/gyo_audio_editor`.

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
