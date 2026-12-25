---
title: Installation
description: What RSANS needs, and how to get it.
---

RSANS 0.1 runs on **Linux**. macOS support will come once it's been tested there. Windows isn't supported.

## What your computer needs

- **Linux** on a 64-bit Intel or AMD processor (x86-64) with AVX2, which most have had since 2013.
- **Ubuntu 22.04, Debian 12, or newer**, or another distribution from 2022 on.

## Downloading RSANS

Each release is on the [Releases page on GitHub](https://github.com/dariustb/rsans/releases/latest). It comes two ways; pick one:

- **`.deb`** (`RSANS_<version>_amd64.deb`), for Ubuntu, Debian, Linux Mint, Pop!_OS and others based on them. It installs RSANS like any other app, and installs FFmpeg with it.
- **AppImage** (`RSANS_<version>_amd64.AppImage`), for any distribution. It's a single file that runs without installing.

### Installing the .deb

In the folder you downloaded it to, run:

```sh
sudo apt install ./RSANS_0.1.0_amd64.deb
```

with your download's file name. Then open **RSANS** from your applications menu, or run `rsans`. The command line, `rsans-engine`, is installed too; see [Command line](/reference/cli/).

To update RSANS, install a newer `.deb` the same way. To uninstall it, run `sudo apt remove rsans`.

### Running the AppImage

Make the file runnable, then run it:

```sh
chmod +x RSANS_0.1.0_amd64.AppImage
./RSANS_0.1.0_amd64.AppImage
```

You can also run it by double-clicking it in your file manager once it's runnable (in its **Properties**, turn on **Allow executing file as program**, or similar). Keep it anywhere you like, such as `~/Applications`.

AppImages need FUSE 2. If it won't start and mentions `libfuse.so.2`, install it: `sudo apt install libfuse2t64` on Ubuntu 24.04 and newer, or `sudo apt install libfuse2` on older ones.

The AppImage doesn't include FFmpeg; install it as described below.

### Checking the download

Each release has a `SHA256SUMS` file. To make sure a download is complete and unchanged, download that file to the same folder and run:

```sh
sha256sum -c SHA256SUMS --ignore-missing
```

It should say `OK` beside the file you downloaded.

## What else you need

- **FFmpeg**, which RSANS uses to read audio and render videos. The `.deb` installs it for you. Otherwise, install it with your system's package manager (for example `sudo apt install ffmpeg` on Ubuntu, or `sudo pacman -S ffmpeg` on Arch). If it isn't on your `PATH`, set its location under **Advanced settings > FFmpeg** in the app.
- **A Whisper model**, the speech recognition model that hears the words. None comes with RSANS, so download one from inside the app before your first song; see [Whisper models](/guides/whisper-models/).
- **An internet connection**, only to download models. Everything else works offline.

## Where RSANS keeps its files

- **Whisper models** and RSANS's copy of the **pronouncing dictionary**: `~/.local/share/rsans/`
- **Settings**: `~/.config/rsans/settings.json`
- **The app window's own data**: `~/.local/share/com.dariustb.rsans/`

Uninstalling RSANS leaves these, so your models are still there if you install it again. Delete those folders to remove them too.

## Building from source

To build RSANS yourself, follow the steps in the [readme on GitHub](https://github.com/dariustb/rsans#installation). They build both the desktop app and the program it runs.
