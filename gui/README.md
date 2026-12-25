# RSANS desktop app

The desktop GUI for the RSANS engine, built with Tauri 2 (Rust), SvelteKit, TypeScript and Tailwind CSS.

## Setup
Requires Node.js, Rust and [Tauri's system dependencies](https://v2.tauri.app/start/prerequisites/).

```sh
npm install
```

The app runs the engine, `rsans-engine`, as a sidecar, so build the engine first from the repository root (see the main readme):
```sh
cmake -S engine -B engine/build && cmake --build engine/build
```
Building the app copies `engine/build/src/rsans-engine` into `src-tauri/binaries/`, where Tauri bundles it from. Set `RSANS_ENGINE` to use another `rsans-engine` binary. In a plain browser (`npm run dev` without Tauri) there's no engine, so runs are simulated.

Building also copies the other files installed with the app into `src-tauri/bundled/`: the pronouncing dictionary and its license from `engine/cmudict/`, and whisper.cpp's model list, download script and license from the checkout the engine was built with. So configure the engine before building the app. The installed app copies the dictionary to `~/.local/share/rsans/cmudict/` (or `$XDG_DATA_HOME/rsans/`) and downloads models to `~/.local/share/rsans/models/`, since where an AppImage is mounted changes each time it runs. A debug build (`npm run tauri dev`) downloads models to `engine/models/` instead, beside the one the engine's build downloads.

## Commands
Run these from this folder:

| Command | Purpose |
|---|---|
| `npm run tauri dev` | Run the app with hot reload |
| `npm run tauri build` | Build a release binary and installers |
| `npm run check` | Type-check the frontend |
| `npm test` | Run the frontend's unit tests (Vitest); `npm run test:watch` reruns them on changes |
| `sh scripts/dev-desktop-entry.sh` | Linux, once: gives `tauri dev` windows the app's icon (see below); `--remove` undoes it |

On Linux under Wayland, a window's icon comes from an installed `.desktop` file named after it (`rsans.desktop`), not from the app. Installers include one, but a dev build doesn't, so its window shows the desktop's fallback icon (an orange W on KDE) until you run the script above. It installs a hidden launcher and the icon for your user, in `~/.local/share`. Run it again after changing the icon.

The icon's source is `app-icon.svg`. After changing it, render it to a 1024 px PNG and run `npx tauri icon <that PNG>` to remake `src-tauri/icons/` (then delete the `android/` and `ios/` folders it adds), render it again at 128 px as `static/favicon.png`, and copy it to `../docs/src/assets/rsans-icon.svg` and `../docs/public/favicon.svg`.

## Layout
- `src/`: the SvelteKit frontend, built as a static single-page app
- `src-tauri/`: the Rust backend and Tauri configuration
