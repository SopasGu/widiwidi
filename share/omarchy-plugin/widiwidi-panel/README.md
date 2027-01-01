# Widiwidi panel

A talking-hand icon for the Omarchy bar. Click it to read the latest dictation, change the microphone or language, manage replacements, or open Widiwidi settings.

![Panel with an example dictation](https://raw.githubusercontent.com/SopasGu/widiwidi/master/docs/panel.png)

## Requirements

Install [Widiwidi](https://github.com/SopasGu/widiwidi) and select it with `omarchy default dictation widiwidi`. The app runs recognition and manages the microphone. This panel calls `widiwidi` on PATH and reads the local status file in `$XDG_RUNTIME_DIR/widiwidi/`.

## Enable the panel

The app installer registers a bundled copy. Run `omarchy plugin enable widiwidi.panel` to show it or `omarchy plugin disable widiwidi.panel` to hide it. Dictation works either way.

If you installed the service without the bundled panel, extract the separate panel archive into `~/.config/omarchy/plugins/widiwidi.panel/` so that `manifest.json` is directly inside that folder. Run `omarchy-shell shell rescanPlugins` before enabling it. Install only one copy of the plugin.

## Privacy

Opening the panel can reveal dictated text on screen. The widget has no network requests of its own. Selecting an uncached language can trigger a model download through Widiwidi.

MIT. See the [license](https://github.com/SopasGu/widiwidi/blob/master/LICENSE).
