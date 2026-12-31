# Widiwidi

Widiwidi dictates into the focused window. Telegram TinyASR runs on the CPU, in a user service that stays up when the settings window is closed.

![Widiwidi language settings](screenshot.png)

Alt+Space toggles a take and holding Right Alt talks, once Widiwidi is the dictation backend. Omarchy owns those keys and calls `omarchy-dictation`. Select this backend with `omarchy default dictation widiwidi`.

The pasted text is TinyASR's second pass, after the replacement rules. Auto-paste uses `omarchy-clipboard-paste-text --universal`.

## Shortcuts

| Key | Action |
| --- | --- |
| F1, Ctrl+? | Show the shortcuts |
| Ctrl+Q | Quit |
| Ctrl+W | Close the window |
| Ctrl+1 | Language |
| Ctrl+2 | Microphone |
| Ctrl+3 | Vocabulary |
| Ctrl+4 | History |
| Ctrl+Shift+D | Delete all history |

Change settings with the `widiwidi` CLI. It checks each value and applies it immediately.

## Engine

The first run downloads the English pack (`en-ru-uk`), spoken-language identification, and the voice activity model, and says so before the download. Another pack is downloaded when that language is chosen. The TinyASR revision is pinned in `TINYASR_COMMIT`. `bin/fetch-tinyasr` clones it, and `bin/build` compiles the runtime.

Recognition stays on the CPU. One language is loaded per take.
