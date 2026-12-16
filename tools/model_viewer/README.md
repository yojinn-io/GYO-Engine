# GYO Model Viewer

Shows a model's animation clips, places events on a clip's timeline, and gives
event names the sounds they play. It saves them in its own document
(`gyo.model_events`), which names the model and sound files by paths relative
to its folder. Like a DCC tool, it knows no content root, catalog or id: it
reads and writes its own document, and AssetBuilder turns the document into
the game's data. One executable has the window and the command line
(`info`, `roundtrip`).

## Build

```sh
cmake --preset dev -B build/target/_build/model -DGYO_GAMES= -DGYO_TOOLS=model_viewer -DBUILD_TESTING=ON
cmake --build build/target/_build/model --target gyo_model_viewer
```

The default variant is `gui` (window and command line), released in the
toolchain package (`release=true` in `config/tools.csv`).
`-DGYO_TOOLS=model_viewer:cli` builds the command line alone, without a
window, SDL or Dear ImGui.

## Window

```sh
gyo_model_viewer                              # nothing open
gyo_model_viewer weapon.fbx                   # a model (a path ending in .fbx)
gyo_model_viewer viewmodel.model_events.json  # a document (a path ending in .json)
```

- **File**: New document, Open document, Open model, Save, Save as, Preview
  mesh, No preview mesh, Quit. Files are chosen in the system's dialog; "Stop
  waiting" lets a dialog that never answers go.
- **Clips** (left): the model's clips with their lengths, and the rest pose.
  Files the document names that are not there are listed under them.
- **Preview**: the model drawn at the playhead, its skeleton over it. Drag to
  turn, the wheel to zoom. With a preview mesh, the clip is moved onto the
  mesh's nodes of the same names and the mesh is drawn.
- **Playback**: Play/Pause (Space), Loop, Speed. Click the timeline to seek;
  drag an event's marker to move it. Markers light up as the playhead passes.
  The sounds play as the game plays them: an event's sound starts its
  `sync_seconds` before the event, and at another speed the event's time is
  scaled as the game scales it. Without an audio device the viewer runs and
  says the sounds are silent.
- **Events** (right): add one at the playhead, select one to seek to it,
  rename it, set its seconds, or remove it (x, or Delete).
- **Sounds**: an event name's WAV (48000 Hz PCM16, the audio Module's clip
  format), `sync_seconds`, gain and group. A sound belongs to the event name,
  not to one clip.
- **Edit**: Undo (Ctrl+Z), Redo (Ctrl+Shift+Z).
- **Closing** with changes not saved asks first. A save is refused when the
  file was changed by someone else since it was opened or saved.

## The document

```json
{
  "schema": "gyo.model_events",
  "version": 1,
  "preview_mesh": "models/Nailer_FPS.fbx",
  "clips": [
    {
      "model": "animations/Nailer_FPS_Reload.fbx",
      "clip": "Armature|Reload",
      "events": [
        {
          "seconds": 1.8870078722635908,
          "event": "magazine_in"
        }
      ]
    }
  ],
  "sounds": {
    "magazine_in": {
      "sound": "../../../audio/gun_reload.wav",
      "sync_seconds": 0.33,
      "gain": 0.8,
      "group": "effects"
    }
  }
}
```

- Paths are relative to the document's folder, with `/`. The viewer writes
  them with engine/io's `NativeReferenceTo` and reads them with
  `ResolveNativeReference`. A folder moved with its files still opens. A file
  on another drive has no such path, and the document is not saved there.
- A path that starts with `/` or a drive (`C:`), or has a `\` anywhere, on
  any system, or whose `..` go above the file system's root, names no file:
  the document still opens, the path is shown as a broken reference, is not
  read, and is written back as it was until that sound, preview mesh or model
  is chosen again (the same file as written too). Undo brings the mark back.
- Whether a path is content the game can load (under the content root, no
  `\` or `:`, the file there, its case right on a case-sensitive system) is
  AssetBuilder's to check when it builds, not the viewer's.
- A clip appears once per model (models compared once their paths are
  resolved); its events are in order of their seconds,
  finite and not below 0, and within the clip's length when its model loads.
- `gain` is from 0 to 8 (the audio Module's limit). `sync_seconds` is not
  below 0; `group` is optional. What the game further requires (a gain of at
  most 4, a group it knows) is AssetBuilder's to check.
- A sound's event need not be an event of a clip (the game plays some itself).
- A file the document names that is not there is told, not refused: the
  document can be written before its files are in place.
- A member the format does not have is refused. The viewer writes every number
  so it reads back bit for bit.

## Command line

```sh
gyo_model_viewer info weapon.fbx
gyo_model_viewer info viewmodel.model_events.json
gyo_model_viewer roundtrip viewmodel.model_events.json
```

- `info` on a model: its nodes, meshes, materials and clips. On a document: its
  clips and events, each clip checked against its model, its sounds, and the
  files it names that are not there.
- `roundtrip` reads a document, checks it against its models, writes it again
  in memory as the viewer saves it and says whether the text comes back byte
  for byte (a path written longer than the viewer writes it does not).
- Files are only read.

Exit status: 0 done, 2 usage, 3 a file could not be read, 4 an invalid
document, model or path.
