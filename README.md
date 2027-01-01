# Widiwidi

**Private voice dictation for [Omarchy](https://omarchy.org), powered by [Telegram’s TinyASR](https://huggingface.co/TelegramMessenger/TinyASR).**

Put your cursor where you’d normally type. Hold **Right Alt**, say what’s on your mind, and let go. Widiwidi pastes your words into the app you’re already using.

![Widiwidi’s recording indicator transcribing “I can write a note without using the keyboard”](docs/demo.gif)

*Live preview using synthetic speech.*

For a longer thought, press **Alt+Space** once to start and again to finish. You can close the settings window and keep dictating.

- **Your voice stays on your computer.** TinyASR runs on your CPU. Widiwidi never sends audio or transcripts to a speech service.
- **You control your history.** New installs keep dictations for 48 hours. Turn history off to skip saving transcripts and retry audio.
- **Works offline.** Download your language pack once and dictate without an internet connection.
- **Free and open source.** No account, subscription, API key, or dedicated GPU required.
- **Built for Omarchy.** Use the dictation shortcuts you already have. Add the bar icon if you want quick access to settings and recent text.

[Install the beta](#install-the-beta) · [Privacy and storage](#privacy-and-storage) · [Build from source](#build-from-source)

## Install the beta

On an up-to-date **x86-64 Omarchy** desktop, download the [v0.2.2 Arch package](https://github.com/SopasGu/widiwidi/releases/download/v0.2.2/widiwidi-0.2.2-1-x86_64.pkg.tar.zst) and [SHA256SUMS](https://github.com/SopasGu/widiwidi/releases/download/v0.2.2/SHA256SUMS) into the same folder.

The beta package is unsigned. Open a terminal in that folder and verify the download.

```bash
sha256sum --check --ignore-missing SHA256SUMS
```

Once the package reports `OK`, install it and select Widiwidi as your default dictation backend.

```bash
sudo pacman -U ./widiwidi-0.2.2-1-x86_64.pkg.tar.zst
omarchy default dictation widiwidi
```

The first launch downloads about **37 MiB** for English, Russian, Ukrainian, language detection, and voice detection. Once Widiwidi says **Ready**, open a text editor and try **Right Alt**.

<details>
<summary>Requirements and upgrades from a local build</summary>

You’ll need Omarchy’s dictation commands, PipeWire’s PulseAudio compatibility service, and a working microphone. Setup starts a systemd user service, enables it at login, and registers the optional bar panel.

If you previously installed from source, run `type -a widiwidi`. An older copy in `~/.local/bin` can take precedence over `/usr/bin/widiwidi`. Move the old executable and its Omarchy adapter scripts aside before selecting the packaged backend.

</details>

## Make it yours

Open **Widiwidi** from the launcher or run `widiwidi settings`. Changes made in the app, bar panel, or CLI update both open interfaces.

### Choose a language

Use **Auto** to detect one language per recording, or pick a language yourself. Widiwidi downloads additional packs as needed, typically 30–38 MiB each. **Going offline?** Select an installed language first so Auto won’t request a new pack.

![Widiwidi language picker showing installed and available languages](screenshot.png)

### Get names right

If “oh marchy” keeps showing up in your notes, add a replacement under **Vocabulary**. You can also do it from the terminal.

```bash
widiwidi vocab replace "oh marchy" Omarchy
widiwidi vocab preview "oh marchy on hyprland"
```

With the default vocabulary, the preview reads **Omarchy on Hyprland**. Widiwidi applies replacements after the final recognition pass, so the pasted text can differ from the live preview.

### Keep the controls in your bar

The optional panel comes with the app. Click the hand icon to read your last dictation, switch microphones, or turn off auto-paste.

```bash
omarchy plugin enable widiwidi.panel
```

![Widiwidi panel showing the last dictation, language, microphone, and quick settings](docs/panel.png)

You can hide the panel with `omarchy plugin disable widiwidi.panel` and keep using both shortcuts.

## Privacy and storage

**Speech recognition happens entirely on your machine.** Widiwidi contacts Hugging Face to download models. The host can see which pack you request. Widiwidi verifies new downloads against [pinned SHA-256 hashes](models.sha256).

- **Microphone** — By default, Widiwidi closes the microphone between recordings. Leave **Keep microphone ready** off to keep that behavior.
- **History** — New installs keep plaintext transcripts and failed attempts for **48 hours**. If recognition fails, Widiwidi can save a WAV file locally for retry. Upgrades preserve your saved retention period.
- **History off** — Uncheck **Save dictation history** in **History**, or turn off **Save history** in the panel. Widiwidi stops saving new transcripts, failed attempts and retry audio. The recording indicator still shows a live preview. The panel and `widiwidi read` stop showing the last dictation. Existing entries remain in History until they expire or you choose **Delete history**.
- **Clipboard** — Widiwidi copies the final text to your clipboard and pastes into the focused window. Turning off auto-paste still copies the text. Clearing Widiwidi history leaves copies in other apps and clipboard managers untouched.

<details>
<summary>Local files and history controls</summary>

| Default path | Contents |
| --- | --- |
| `~/.config/widiwidi/settings.json` | Preferences and vocabulary |
| `~/.local/share/widiwidi/models/` | Downloaded models |
| `~/.local/share/widiwidi/history.json` | Transcripts and failed attempts |
| `~/.local/share/widiwidi/audio/` | Recordings saved for retry |
| `$XDG_RUNTIME_DIR/widiwidi/` | Control socket, cue sounds, and `status.json` with the live preview and last transcript |

The service checks for expired entries at startup and every minute while running. Retention is in seconds. **Zero keeps history indefinitely.** Use the separate switch to stop saving new dictations.

```bash
widiwidi general set historyEnabled false                # Stop saving
widiwidi general set historyEnabled true                 # Resume saving
widiwidi general set recordingPreservationPeriod 172800  # Keep 48 hours
```

If shortening the period would delete entries, review the count before repeating with `--confirm`. To delete **all** saved dictations and retry audio, run `widiwidi history clear --confirm`.

</details>

## Keyboard and terminal

<details>
<summary>Settings shortcuts</summary>

| Shortcut | Action |
| --- | --- |
| Ctrl+1 through Ctrl+4 | Language, Microphone, Vocabulary, History |
| Ctrl+Shift+D | Ask to clear history |
| F1 or Ctrl+? | Show shortcuts |
| Ctrl+W or Ctrl+Q | Close settings |

</details>

<details>
<summary>CLI examples and agent integration</summary>

```bash
widiwidi status
widiwidi language show
widiwidi language set en
widiwidi audio show
widiwidi audio select default
widiwidi general set autoPasteEnabled false
widiwidi history list --limit 5
widiwidi transcribe ./note.wav
```

File transcription returns JSON without pasting or adding a history entry. Use `widiwidi cancel` to discard an active recording. Run `widiwidi help` for all commands. Agent users can review the [optional skill](share/skill/SKILL.md) before running `widiwidi skill install`.

</details>

## Troubleshooting

- **No input** — Check `pactl list short sources` and choose a working input in Microphone.
- **No paste** — Check `widiwidi read` or History. Some apps reject simulated paste even if the clipboard helper succeeds.
- **Missing language** — Check your connection and retry the selection. To retry first launch, run `systemctl --user restart widiwidi.service`.
- **Service unavailable** — Run `widiwidi doctor` and `journalctl --user -u widiwidi.service -n 40`. Review output for private information before sharing it.
- **Panel missing** — Run `omarchy-shell shell rescanPlugins` and then `omarchy plugin enable widiwidi.panel`.

## Build from source

<details>
<summary>Build, test, and install from a Git checkout</summary>

```bash
sudo pacman -S --needed base-devel git cmake rust dbus curl jq zlib ffmpeg \
  qt6-base qt6-declarative qt6-svg qt6-wayland layer-shell-qt \
  libpulse pipewire-audio wl-clipboard hicolor-icon-theme espeak-ng ttf-dejavu
git clone https://github.com/SopasGu/widiwidi.git
cd widiwidi
bin/fetch-tinyasr
cargo build --offline --release --features c-api --manifest-path third_party/tinyasr/Cargo.toml
bin/build
bin/test-models
dbus-run-session -- bin/test
WIDIWIDI_TEST_MODELS="$PWD/build/test-models" tests/service.sh build/widiwidi
cmake --install build --prefix "$HOME/.local"
omarchy default dictation widiwidi
```

On Omarchy, run `tests/panel.sh` to check live settings changes between the app and bar panel in an isolated session.

Ensure `~/.local/bin` is on your desktop session’s PATH. The release’s `-source.tar.gz` includes the pinned TinyASR sources, so skip cloning and `bin/fetch-tinyasr` when building that archive. The tests use separate models and synthetic input. They do not use your microphone or clipboard.

</details>

## Uninstall

Run `omarchy-remove-dictation-widiwidi` before removing the executable. For a package install, run `sudo pacman -R widiwidi`. For a local build, review `build/install_manifest.txt` for the files installed under your prefix. Select another backend through Omarchy’s defaults if needed.

Removal keeps preferences, models, and history. Clear history before uninstalling if desired. For a full cleanup, remove the Widiwidi-specific config and data directories listed above after the service stops.

## Credits and license

[MIT](LICENSE). Based on the Omarchy app templates. Widiwidi uses [TinyASR and tinylid](https://github.com/dkaraush/tinyasr) under Apache-2.0 and [Silero VAD](https://github.com/snakers4/silero-vad) under MIT. See [third-party notices](licenses/NOTICE).
