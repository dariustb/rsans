<!-- Project Shields -->
![GitHub repo size][repo-size]
[![Engine][engine-svg]][engine-url]
[![GUI][gui-svg]][gui-url]
[![codecov][codecov-svg]][codecov-url]

<!-- Readme Text -->
<p align="center"><img src="gui/app-icon.svg" alt="RSANS icon: three lyric lines, each ending in its rhyme color" width="128" height="128"></p>

# RSANS Lyric Alignment & Visualization Engine

## Overview
RSANS is an offline-first tool that turns a song into a time-synchronized lyric video. It transcribes the vocals with [Whisper.cpp](https://github.com/ggml-org/whisper.cpp) offline speech recognition to get each word and its timing, groups rhyming words automatically using the [CMU Pronouncing Dictionary](https://github.com/cmusphinx/cmudict), and renders karaoke-style highlights with [FFmpeg](https://ffmpeg.org/).

It can be used two ways:
- **Desktop app:** `rsans`, with a live preview of the video, editing of the words, their timing and their lines, and every step a click away. See [gui/README.md](gui/README.md) to build it.
- **Command line:** subcommands that read and write a project file (`.rsans`, JSON inside), for scripts and automation.

The user guide for the desktop app is a documentation site in `docs/` (run `npm install && npm run dev` there to read it).

## Repository layout
- `engine/`: the C++ engine, `rsans-engine`, with its CMake build (`engine/CMakeLists.txt`), source (`engine/src/`) and tests (`engine/tests/`). It builds to `engine/build/`.
- `gui/`: the desktop app, `rsans` (see [gui/README.md](gui/README.md)), which runs the engine.
- `docs/`: the user guide, an [Astro Starlight](https://starlight.astro.build) site (see [docs/README.md](docs/README.md)).

## Features
- Offline audio processing (no cloud dependency)
- Accepts WAV, FLAC, OGG, Opus, MP3 and AIFF audio at any sample rate (AAC/M4A is not supported)
- Word-level timing via offline speech recognition
- Automatic rhyme detection, with rhyming words color-grouped, and rhymes inside words marked by hand
- Karaoke-style word highlighting, with lyrics that scroll smoothly when there are more lines than fit, and can rubberband back to the start so the video loops
- Colors for the lyrics, the title and artist, the header box and the background (or the app's RSANS-style mesh); lyrics left-aligned or centered
- Song playback while editing (play, pause, stop)
- Video export with burned-in visuals using FFmpeg
- Project checks before each step, listing every missing or invalid setting at once
- Pickers for installed fonts and for Whisper models, with downloads of missing models
- Projects saved and loaded as `.rsans` files, with autosave (on by default, in the File menu) or unsaved-changes prompts
- File-driven CLI workflow using the same project files, for scripting
- Desktop app:
  - The title, artist and cover filled in from the audio file's tags
  - A live preview of the video that follows the song, where the cover's border, the cover and the header's width are set by dragging
  - Editing of the words: correcting, adding and deleting them, moving them between lines, and setting rhyme groups by hand
  - Syncing words by hand from the playhead, with pinned anchors, and nudging their starts and ends
  - Undo and redo of every edit to the words, including transcribing and detecting rhymes
  - A warning before export for any line too wide for the video
  - Whisper models listed and downloaded for you, into `~/.local/share/rsans/models/`

## Requirements

### To build
- CMake 3.28 or newer
- A C++17 compiler (GCC or Clang) and a C compiler
- pkg-config, git, and clang-tidy (run on the project's own code during the build)
- libass and libsndfile development packages
- Internet access when configuring: whisper.cpp, CLI11, nlohmann/json, dr_libs, stb, CMUdict, and GoogleTest are downloaded by CMake

On Ubuntu/Debian:
```sh
sudo apt install build-essential cmake git pkg-config clang-tidy libass-dev libsndfile1-dev
```

### To run
- **FFmpeg** on your `PATH` (or pass `--ffmpeg /path/to/ffmpeg`). Used to convert audio for transcription and to render the video.
- **A Whisper model** in ggml format (`ggml-*.bin`). The build downloads `base.en` (about 142 MiB) to `engine/models/ggml-base.en.bin` the first time, and checks it against its published SHA-1. Configure with `-DRSANS_WHISPER_MODEL=base` (or another model's name) to download a different one, or with `-DRSANS_DOWNLOAD_WHISPER_MODEL=OFF` to skip it; it's always skipped in GitHub Actions. The desktop app also lists whisper.cpp's models and can download them for you: into `~/.local/share/rsans/models/` once installed, or `engine/models/` when run from the repository with `npm run tauri dev`. Or fetch one with whisper.cpp's download script, e.g. `base.en`:
  ```sh
  sh engine/build/_deps/whisper-src/models/download-ggml-model.sh base.en
  ```
- **The CMU Pronouncing Dictionary**, copied to `engine/cmudict/cmudict.dict` by the build. The desktop app is installed with its own copy, which it keeps in `~/.local/share/rsans/cmudict/` so projects can refer to it.

Linux (x86-64) is supported. macOS isn't yet: it will be once it's been tested there. Windows is not supported.

## Installation
### Download
The desktop app for Linux (x86-64), as a `.deb` or an AppImage, is on the [Releases page](https://github.com/dariustb/rsans/releases/latest). The `.deb` also installs `rsans-engine` and FFmpeg:
```sh
sudo apt install ./RSANS_0.1.0_amd64.deb
```

The [installation guide](docs/src/content/docs/start/installation.md) covers both, and what else RSANS needs.

### Build from source
Build:
```sh
cmake -S engine -B engine/build
cmake --build engine/build
```

Install rsans-engine to ~/.local/bin (make sure this is on your PATH):
```sh
cmake --install engine/build --prefix ~/.local
```

## How to Use

### Command line
```sh
# Transcribe the audio into timed words
rsans-engine analyze -i project.rsans -o out.rsans

# Detect rhymes in the transcribed words
rsans-engine rhyme -i project.rsans -o out.rsans

# Export video based on project data
rsans-engine export -i project.rsans -o out.mp4

# Full run of analyze -> rhyme -> export
rsans-engine full -i project.rsans -o out.mp4

# Use a specific ffmpeg binary (works with any subcommand)
rsans-engine --ffmpeg /opt/ffmpeg/bin/ffmpeg full -i project.rsans -o out.mp4

# List what each step still needs, without running anything
rsans-engine validate -i project.rsans

# Print the version, e.g. "rsans-engine 0.1.0"
rsans-engine --version
```

Running `rsans-engine` with no subcommand prints the help.

Each step checks that the project has what it needs before starting, and lists every problem if it doesn't:
```
Error: Project is not ready to run:
  model.path: file not found: models/ggml-base.en.bin
  cmudict: is required
```

`rsans-engine validate` exits with 0 if the project could be read, even if steps aren't ready, and 1 if it couldn't.

#### Stopping a step
`SIGTERM`, `SIGINT` (Ctrl+C) or `SIGHUP` stops a step cleanly: ffmpeg is stopped, temporary files and partial videos are deleted, no output project is written, and `rsans-engine` exits with code 130. A second signal ends it at once, for when it can't respond: a Whisper model can't be interrupted while loading, so the first signal takes effect once it has loaded. `SIGKILL` skips the cleanup.

The steps have no pause of their own, but `SIGSTOP` and `SIGCONT` pause and resume one. Send them to the whole process group, since ffmpeg shares it and `rsans-engine` won't pass them on. A paused process acts on `SIGTERM` only after `SIGCONT`.

| Exit code | Meaning |
|---|---|
| 0 | Finished |
| 1 | Failed, or the help was printed |
| 130 | Stopped by a signal, or because whatever was reading `--json` output went away |

#### Machine-readable output
`--json` (before the subcommand) reports on stdout for other programs to follow, one JSON object per line, flushed straight away. While a command runs, nothing else is written to stdout or stderr. It's for tools like the desktop app.
```sh
rsans-engine --json analyze -i project.rsans -o out.rsans
```
```json
{"event":"stage","stage":"transcribing","step":"analyze"}
{"event":"progress","fraction":0.14,"step":"analyze"}
{"event":"done","output":"out.rsans","step":"analyze"}
```

| `event` | Other fields | Meaning |
|---|---|---|
| `stage` | `step`, `stage` | A part of a step is starting |
| `progress` | `step`, `fraction` | How far through, from 0.0 to 1.0. Can repeat a value |
| `log` | `step`, `level`, `message` | A line from Whisper (`info`, `warn`, `error`) or ffmpeg (`info`) |
| `done` | `step`, `output` (if it wrote a file) | A step finished |
| `error` | `message`, `errors` | The command failed. `errors` lists `{field, message}` for each setting that stopped a step, and is empty for other failures |
| `cancelled` | | The step was stopped (see above) |
| `validation` | `steps` | From `validate`: for each of `analyze`, `rhyme`, `export` and `full`, `ready` and `errors` |

| `step` | Its stages, in order | Progress reported during |
|---|---|---|
| `analyze` | `converting-audio` (only if the audio needs it), `loading-model`, `transcribing` | `transcribing`: once per roughly 30 seconds of audio, so a short song may jump from 0 to 1 |
| `rhyme` | `detecting-rhymes` | At the end only |
| `export` | `building-subtitles`, `rendering` | `rendering`: every half second or so |

`full` reports the steps in turn. Progress restarts from 0 for each.

## Project File
A project is a `.rsans` file containing JSON. The desktop app saves projects with this extension; the command line reads and writes any file name (older `.json` projects work everywhere). Every field shown below is required except `cmudict`, and `header.mediaHeight`, `header.mediaOffset`, `header.background`, `header.textColor`, `header.width`, `layout.align`, `layout.textColor` and `layout.rubberband` (not shown) are optional too, though a required path can be an empty string until a step needs it. A missing field or a wrong type stops the project being read, with an error saying where (`Invalid project file: (/header) key 'title' not found`). Fields RSANS doesn't know about are ignored, and aren't kept when it writes a project. A minimal one, before `analyze` has been run:
```json
{
    "header": {
        "title": "Song Title", "titleSize": 64,
        "artist": "Artist Name", "artistSize": 36,
        "fontName": "DejaVu Sans", "fontPath": "fonts/DejaVuSans.ttf",
        "media": "cover.png"
    },
    "audio": { "path": "song.mp3", "length": null },
    "video": { "width": 1080, "height": 1920, "background": "white" },
    "layout": {
        "fontName": "DejaVu Sans", "fontPath": "fonts/DejaVuSans.ttf",
        "fontSize": 48, "lineHeight": 60
    },
    "model": { "path": "models/ggml-base.en.bin" },
    "cmudict": "engine/cmudict/cmudict.dict",
    "colorSwatch": ["#FF8800", "#00AAFF", "#AA55FF"],
    "tokens": []
}
```

| Field | Notes |
|---|---|
| `header.title`, `header.artist` | Required, shown above the lyrics |
| `header.media` | Required cover image: PNG, JPEG, BMP, GIF or TGA (not video) |
| `header.mediaHeight` | Optional. Where the cover ends and the lyrics begin, in video pixels from the top: the cover is cut off there and the header sits on it. Leave it out, or set it to 0, for the cover's own height when it fills the width. The GUI sets it when you drag the border in the preview |
| `header.mediaOffset` | Optional. When the cover is taller than `header.mediaHeight`, how far it's moved up, in video pixels; never further than its bottom meeting the border. Leave it out, or set it to 0, to show its top. The GUI sets it when you drag the cover in the preview |
| `header.background` | Optional. The header box's `#RRGGBB` color. Leave it out for the default clay, `#D98B71` |
| `header.textColor` | Optional. The title's and artist's `#RRGGBB` color. Leave it out for black |
| `header.width` | Optional. The header box's width in video pixels; it stays centered and is never narrower than the title and artist. Leave it out, or set it to 0, to fit the text with 100 pixels either side. The GUI sets it when you drag the header's sides in the preview |
| `header.fontName`, `layout.fontName` | Required font family names, as the font itself names them (e.g. `DejaVu Sans`) |
| `header.fontPath`, `layout.fontPath` | Required font files, installed or not, in any folder |
| `audio.path` | Required. WAV, FLAC, OGG, Opus, MP3 or AIFF (the formats libsndfile reads). AAC/M4A is not supported; convert it first, e.g. `ffmpeg -i song.m4a song.flac` |
| `audio.length` | Seconds. Leave `null` to have it measured from the audio |
| `layout.align` | Optional. `left` or `center`: whether each line of lyrics starts at the left margin or is centered on the video. Leave it out for `left` |
| `layout.textColor` | Optional. The lyrics' `#RRGGBB` color. Leave it out for black. Rhyme highlights are drawn behind the words in their own colors |
| `layout.rubberband` | Optional. When there are more lines than fit, the lyrics scroll at a steady pace, rest after the last word, and at the very end of the video snap back to where they started, like a rubber band, so the video loops seamlessly. Set it to `false` to leave them where the last words stop instead. Leave it out for `true` |
| `video.width`, `video.height` | Required, positive, and even (required by the H.264 encoder) |
| `video.background` | Required. An FFmpeg color name or hex value, or `mesh` for the app's own dark glow with grain ("RSANS-style" in the desktop app) |
| `model.path` | Whisper model, required by `analyze` |
| `cmudict` | Pronouncing dictionary, required by `rhyme` |
| `colorSwatch` | `#RRGGBB` colors for rhyme groups; at least one is needed once there are rhymes |
| `tokens` | The timed words. Filled in by `analyze`, rhyme groups added by `rhyme`, which replaces any groups they had |
| `tokens[].parts` | Optional. Rhymes inside a word: pieces covering it in order, each `{"from", "to", "rhymeIndex", "offsetMs"}`. `from` and `to` count characters (`to` not included), `rhymeIndex` is a group or `null`, and `offsetMs` is when the piece is highlighted, after the word starts (no later than its end). With parts, a word is highlighted by its parts instead of its own `rhymeIndex`, and `rhyme` leaves it alone |
| `tokens[].joinBefore` | Optional. When `true`, the word's highlight is joined to the word before it on its line, with the space and any punctuation between them (a comma, quotes) highlighted too, if that word ends highlighted in the group this one starts in. The join comes on when the later word does. Has no effect otherwise; leave it out for `false` |

What each step needs:
- **analyze:** `audio.path`, `model.path`
- **rhyme:** `cmudict`, and tokens from `analyze`
- **export:** the header, audio, video and layout settings, and tokens from `analyze`
- **full:** everything above, plus at least one color in `colorSwatch`

## Output Format
RSANS produces a rendered video file with time-synchronized lyric visualization burned into the frames.

Primary outputs:
- MP4 video containing the original audio and animated lyric overlays (karaoke-style word highlighting and rhyme-based color grouping)

The lyrics are drawn from ASS subtitles, kept in a temporary file with no name while the video renders, so nothing is left behind, even if the engine is killed.

Intermediate artifacts:
- Project files (`.rsans`, JSON) from `analyze` and `rhyme`, with the words, their timings, and rhyme group assignments

## Versioning
The version is set in one place, the `version` field of `gui/package.json`, and everything else reads it from there:
- The desktop app and its installers (`gui/src-tauri/tauri.conf.json` points to it), shown in the app's About dialog
- The engine's CMake build, as `RSANS_VERSION` (the full version) and `PROJECT_VERSION` (its numbers only, without a pre-release part like `-beta.1`). `rsans-engine --version` prints the full version

To change it, run `npm version <version> --no-git-tag-version` in `gui/` (e.g. `npm version 0.1.0-beta.1 --no-git-tag-version`), or edit the field. The engine's next build picks it up on its own. The documentation site in `docs/` has its own version, which isn't the app's.

### Releasing
1. Set the version as above, and commit it.
2. Tag that commit with the version and a `v` in front, and push the tag:
   ```sh
   git tag v0.1.0-beta.1
   git push origin v0.1.0-beta.1
   ```
3. The Release workflow (`.github/workflows/release.yml`) builds the Linux installers, a `.deb` and an AppImage, on Ubuntu 22.04 so they run there and on newer systems. It stops if the tag doesn't match the version. It attaches them, with a `SHA256SUMS` file, to a draft release, marked as a pre-release if the version has a `-` in it.
4. Check the draft on GitHub, edit its notes, and publish it.

Run the workflow from the Actions tab instead to build the installers without a release; they're kept with the run. The engine is built there with `-DGGML_NATIVE=OFF`, so it runs on any x86-64 CPU with AVX2 rather than only on CPUs like the one that built it.

## Testing
All tests are built as part of the normal build

Run the full test suite:
```sh
cd engine/build
ctest --output-on-failure
```

(Optional) Run the test binary directly:
```sh
cd engine/build/tests
./test_rsans
```

Tests that run FFmpeg are skipped if `ffmpeg` is not on the `PATH`. The export tests and some font tests also skip if the DejaVu Sans font is not installed.

## Limitations
- English-only transcription
- Requires reasonably clean, clearly spoken or sung audio
- Lyrics come from the transcription. Words can be corrected, added and deleted in both UIs, and retimed and moved between lines in the desktop app, but not split or merged
- A line of lyrics wider than the video is cut off at its edge rather than wrapped (the desktop app warns about it before export)
- Audio with no detectable words (e.g. instrumentals) is rejected
- Word-level timing accuracy depends on the speech recognition model
- Does not handle overlapping vocals or polyphonic speech
- The video is rendered offline: the desktop app previews it, but the MP4 only exists once exported
- Text is drawn in the font file's own style: for bold or italic, choose the font's Bold or Italic file (it's never faked)
- Only one transcription can run at a time per process
- Downloading models from the UI needs internet access, `sh`, and curl or wget; everything else runs offline

## License

RSANS is licensed under the [Mozilla Public License 2.0](LICENSE). The programs, libraries and data it uses have their own licenses, listed under **Help > About RSANS > Acknowledgements** in the desktop app. The desktop app is installed with the licenses of the files it ships: whisper.cpp's model list and the CMU Pronouncing Dictionary.

<!-- CI Test Badges -->
[repo-size]:   https://img.shields.io/github/repo-size/dariustb/rsans
[engine-svg]:  https://github.com/dariustb/rsans/actions/workflows/engine.yml/badge.svg
[engine-url]:  https://github.com/dariustb/rsans/actions/workflows/engine.yml
[gui-svg]:     https://github.com/dariustb/rsans/actions/workflows/gui.yml/badge.svg
[gui-url]:     https://github.com/dariustb/rsans/actions/workflows/gui.yml
[codecov-svg]: https://codecov.io/gh/dariustb/rsans/graph/badge.svg?token=1KWNMKFD4K
[codecov-url]: https://codecov.io/gh/dariustb/rsans
