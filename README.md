# Widiwidi

Local voice dictation for [Omarchy](https://omarchy.org). Press **Alt+Space**, speak, then press it again to paste into the focused window. You can also hold **Right Alt** and release it to finish.

![Widiwidi showing a live transcription of a note](docs/demo.gif)

The recording above uses synthetic speech and Widiwidi’s real indicator. The final text comes from a second recognition pass with your vocabulary replacements applied.

Widiwidi runs [TinyASR](https://github.com/dkaraush/tinyasr) on your CPU. No account, API key, or dedicated GPU is required. Once the models you need are installed, recognition works offline. You can close the settings window and keep dictating.

## Install the beta

The [v0.2.0 prerelease](https://github.com/SopasGu/widiwidi/releases/tag/v0.2.0) includes an unsigned x86-64 Arch package. Use an up-to-date Omarchy system with the dictation backend commands, PipeWire’s PulseAudio compatibility service, and a working microphone.

Download the package and `SHA256SUMS` from that release into the same directory. From that directory run

```bash
sha256sum --check --ignore-missing SHA256SUMS
sudo pacman -U ./widiwidi-0.2.0-1-x86_64.pkg.tar.zst
omarchy default dictation widiwidi
```

Check that the package reports `OK` before installing. The last command switches the default dictation backend, enables a systemd user service at login, and registers the optional bar panel. If you installed a previous copy under `~/.local/bin`, check `type -a widiwidi` for a local executable shadowing the package.

First launch downloads about **37 MiB** from Hugging Face for the English/Russian/Ukrainian pack, language identification, and voice detection. Additional packs are typically 30–38 MiB each. Selecting **Auto** can trigger a download when a new language is detected. Choose an explicit installed language before going offline. Widiwidi checks new downloads against [pinned SHA-256 hashes](models.sha256).

## Using Widiwidi

Open **Widiwidi** from the launcher or run `widiwidi settings`. Omarchy owns the global shortcuts. No extra keybindings are needed.

![Language and model settings](screenshot.png)

| Shortcut | Action |
| --- | --- |
| Alt+Space | Start or finish a dictation |
| Hold Right Alt | Record while held |
| Ctrl+1 through Ctrl+4 | Language, Microphone, Vocabulary, History |
| Ctrl+Shift+D | Ask to clear history |
| F1 or Ctrl+? | Show shortcuts |
| Ctrl+W or Ctrl+Q | Close settings |

### Optional bar panel

Run `omarchy plugin enable widiwidi.panel` to add the hand icon. Click it to check the last dictation or change settings. Hide it with `omarchy plugin disable widiwidi.panel`. The app already includes the panel, so you only need the separate archive for a standalone plugin installation.

![Bar panel with example text and settings](docs/panel.png)

### CLI

```bash
widiwidi status
widiwidi language show
widiwidi language set en
widiwidi audio show
widiwidi audio select default
widiwidi vocab replace "oh marchy" Omarchy
widiwidi vocab preview "oh marchy on hyprland"
widiwidi general set autoPasteEnabled false
widiwidi transcribe ./note.wav
```

Turning off auto-paste still copies the text. File transcription returns JSON without pasting or adding a history entry. Use `widiwidi cancel` to discard an active recording. Run `widiwidi help` for all commands. Agent users can review the [optional skill](share/skill/SKILL.md) before running `widiwidi skill install`.

## Privacy and storage

Speech recognition stays on this device. Model requests reveal the requested pack to the download host. The microphone normally closes after a recording. Leave **Keep microphone ready** off if you want the input closed between recordings.

| Default path | Contents |
| --- | --- |
| `~/.config/widiwidi/settings.json` | Preferences and vocabulary |
| `~/.local/share/widiwidi/models/` | Downloaded models |
| `~/.local/share/widiwidi/history.json` | Plaintext transcripts and failed attempts |
| `~/.local/share/widiwidi/audio/` | WAV files retained for failed attempts |
| `$XDG_RUNTIME_DIR/widiwidi/` | Control socket, partial and last transcript in status.json, cue sounds |

History defaults to **30 days**. The running service checks for expired entries every minute. A retention value of **0 keeps history indefinitely**. There is no history-off mode in this beta.

```bash
widiwidi history list --limit 5
widiwidi general set recordingPreservationPeriod 86400
widiwidi history clear --confirm
```

The second command requests one day of retention. If it would delete anything, review the count before repeating with `--confirm`. The last command deletes all saved dictations and retry audio. Clearing Widiwidi history cannot clear other apps, terminal output, or your clipboard manager. Keep the intended window focused until pasting finishes.

## Troubleshooting

- **No input** — Check `pactl list short sources` and choose a working input in Microphone.
- **No paste** — Check `widiwidi read` or History. Some apps reject simulated paste even if the clipboard helper succeeds.
- **Missing language** — Check your connection and retry the selection. To retry first launch, run `systemctl --user restart widiwidi.service`.
- **Service unavailable** — Run `widiwidi doctor` and `journalctl --user -u widiwidi.service -n 40`. Review output for private information before sharing it.
- **Panel missing** — Run `omarchy-shell shell rescanPlugins` and then `omarchy plugin enable widiwidi.panel`.

## Build from a Git checkout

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

Ensure `~/.local/bin` is on your desktop session’s PATH. The release’s `-source.tar.gz` includes the pinned TinyASR sources, so skip cloning and `bin/fetch-tinyasr` when building that archive. The tests use separate models and synthetic input. They do not use your microphone or clipboard.

## Uninstall

Run `omarchy-remove-dictation-widiwidi` before removing the executable. For a package install, run `sudo pacman -R widiwidi`. For a local build, review `build/install_manifest.txt` for the files installed under your prefix. Select another backend through Omarchy’s defaults if needed.

Removal keeps preferences, models, and history. Clear history before uninstalling if desired. For a full cleanup, remove the Widiwidi-specific config and data directories listed above after the service stops.

## Credits and license

[MIT](LICENSE). Based on the Omarchy app templates. Widiwidi uses [TinyASR and tinylid](https://github.com/dkaraush/tinyasr) under Apache-2.0 and [Silero VAD](https://github.com/snakers4/silero-vad) under MIT. See [third-party notices](licenses/NOTICE).
