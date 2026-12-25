---
title: Whisper models
description: Choosing and downloading the speech recognition model RSANS uses.
---

RSANS hears the words of a song with a **Whisper model**. You choose one for each project, on the Project step under **Transcription**.

## Which model?

Models come in sizes. Larger ones hear more words correctly, but they're slower and take more space:

| Model | Download size | |
|---|---|---|
| `tiny.en` | 75 MiB | Fastest, least accurate |
| `base.en` | 142 MiB | A good balance to start with |
| `small.en` | 466 MiB | More accurate, slower |
| `medium.en` | 1.5 GiB | More accurate still, much slower |
| `large-v3-turbo` | 1.5 GiB | Close to `large-v3`, but faster |
| `large-v3` | 2.9 GiB | Most accurate, slowest |

If a song comes out with many misheard words, try a larger model.

RSANS transcribes English, so the English-only models (ending in `.en`) are offered first. Tick **Show all models** to see every variant.

## Downloading a model

The model list marks the ones you've installed, and shows the download size of the rest (a `~` means the size is estimated). Choose a model that isn't installed and press **Download**. You can see its progress and cancel it; a cancelled or failed download leaves nothing behind.

Downloading needs an internet connection. Once a model is installed, transcribing works offline.

Models are kept in `~/.local/share/rsans/models` (or `$XDG_DATA_HOME/rsans/models` if that's set), where every project can use them. Delete a model's file there to free its space.

The list of models comes with RSANS. To list them from your own copy of [whisper.cpp](https://github.com/ggml-org/whisper.cpp) instead, for models newer than your version of RSANS, set **Advanced settings > whisper.cpp folder** on the Project step to that folder.

## Using your own model file

Any Whisper model in ggml format (a `ggml-<name>.bin` file) works. Type or browse to its path in the model field instead of choosing from the list.
