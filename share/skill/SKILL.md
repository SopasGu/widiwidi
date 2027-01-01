---
name: widiwidi
description: >
  Dictate with Widiwidi, the Omarchy dictation service whose only speech
  engine is Telegram TinyASR on the CPU. Use when the user asks to dictate,
  change Widiwidi's language, microphone, replacements, history, paste,
  sounds, indicator, or launch-at-login, or to select the dictation backend.
---

# Widiwidi

Widiwidi is a user service. The settings window is not required for dictation. TinyASR is the only recognizer: no cloud model and no other local model.

Change settings with the `widiwidi` CLI. The CLI checks each value and applies it immediately. Do not edit `~/.config/widiwidi/settings.json` or any other Widiwidi JSON file.

Commands print one JSON object. A failed request has `"ok": false` and a non-zero exit. `widiwidi stop` and `widiwidi cancel` exit 0 when the service is down.

## Dictate

- `widiwidi status` — `ready`, `phase` (`idle` or `recording`), `loadedPack`, `language`, and `last`.
- `widiwidi start [--device NAME]` — start one take. `--device` applies only to that take.
- `widiwidi stop` — second pass, then paste or copy. The stored text is the second pass.
- `widiwidi cancel` — discard the take. Nothing is pasted or stored.
- `widiwidi record` — toggle.
- `widiwidi read` — the latest successful dictation. It remains available if clipboard delivery fails.
- `widiwidi transcribe FILE` — transcribe a wav. Does not paste.

Omarchy owns Alt+Space (toggle) and Right Alt (hold). They call `omarchy-dictation`. Do not bind those keys. Select this backend with `omarchy default dictation widiwidi`.

Auto-paste is on by default and pastes with `omarchy-clipboard-paste-text --universal`. Turn it off to copy only:

```
widiwidi general set autoPasteEnabled false
```

## Language and microphone

- `widiwidi language show`
- `widiwidi language set auto` — tinylid picks the language, then that pack is used.
- `widiwidi language set en` — an explicit id. A missing pack is downloaded then, and only that pack.

The first run downloads the English pack (`en-ru-uk`), tinylid, and the bundled voice-activity model, and says so before the download. Other packs download on selection or automatic detection. Recognition is CPU-only. One language per take.

- `widiwidi audio show`
- `widiwidi audio select default`
- `widiwidi audio select NAME`
- `widiwidi audio set keepMicrophoneReady false`

On a machine with a battery, leave `keepMicrophoneReady` off. An open microphone blocks SOF audio DSP suspend.

## Replacements

Replacements run on the finished text. TinyASR is not given these words as hints.

- `widiwidi vocab show`
- `widiwidi vocab replace "oh marchy" Omarchy`
- `widiwidi vocab remove "oh marchy"`
- `widiwidi vocab preview "oh marchy on hyprland"`

Longer phrases win, each stretch of text is replaced once in a single pass.

## History and service

- `widiwidi history list [--limit N] [--offset N]`
- `widiwidi history delete ID --confirm` — refuses without `--confirm`.
- `widiwidi history clear --confirm` — refuses without `--confirm`.
- `widiwidi history retry ID` — transcribes a failed take again. Does not paste and does not replace the last dictation.
- `widiwidi general set historyEnabled true|false` — turn off to stop saving new transcripts and retry audio. Existing entries keep their retention period.
- `widiwidi general set recordingPreservationPeriod SECONDS [--confirm]` — default 172800 (48 hours) on new installs. `0` keeps history until it is deleted. Shortening refuses without `--confirm` when entries would be deleted.
- `widiwidi general set enableSoundEffects true`
- `widiwidi general set soundEffectVolume 0.7`
- `widiwidi general set showRecordingIndicator true`
- `widiwidi general set launchAtLogin true` — `systemctl --user enable`. Disabling does not stop a running service.
- `widiwidi doctor` — the user service, the TinyASR library, and the English pack.
- `widiwidi settings [language|microphone|vocabulary|history]`
- `widiwidi skill install`
