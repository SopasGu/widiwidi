#!/bin/bash
# Omarchy-only integration test. Exercise the real widget, settings window
# and service together, replacing only the Wayland popup surface.
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
shell=${OMARCHY_PATH:-/usr/share/omarchy}/shell
for item in "$shell"/*; do
  case ${item##*/} in Ui|shell.qml) continue;; esac
  ln -s "$item" "$work/"
done
mkdir "$work/Ui"
for item in "$shell"/Ui/*; do
  [[ ${item##*/} == KeyboardPanel.qml ]] || ln -s "$item" "$work/Ui/"
done
cat > "$work/Ui/KeyboardPanel.qml" <<'QML'
import QtQuick
Item {
  property var anchorItem
  property var owner
  property var bar
  property bool open
  property var focusTarget
  property int contentWidth
  property int contentHeight
  property Component content
  property var loadedContent: loader.item
  property int loadedContentHeight: loader.item ? loader.item.implicitHeight : 0
  function fittedContentWidth(w) { return w }
  function fittedContentHeight(h) { return h }
  Loader { id: loader; active: open; sourceComponent: content; width: parent.contentWidth }
}
QML
cp -r "${WIDIWIDI_TEST_PLUGIN:-share/omarchy-plugin/widiwidi-panel}" "$work/Plugin"
cat > "$work/shell.qml" <<'QML'
import QtQuick
import Quickshell
import "Plugin" as Plugin
ShellRoot {
  FloatingWindow {
    Plugin.BarWidget { id: widget }
    Timer {
      interval: 50
      running: true
      repeat: true
      property int step: 0
      onTriggered: {
        if (!widget.opened) widget.open()
        for (let child of widget.children) {
          let p = child.item
          if (!p || !p.settingsLoaded || !p.launch || !p.languages.length) continue
          let paste = p.homeRows.find(row => row.key === "autoPasteEnabled")
          let history = p.homeRows.find(row => row.key === "historyEnabled")
          if (step === 0 && paste.checked && history.checked) {
            console.log("PANEL_READY")
            step++
          } else if (step === 1 && !paste.checked) {
            p.point(p.homeRows.indexOf(paste))
            p.activate()
            step++
          } else if (step === 2 && paste.checked && !p.busyKey) {
            p.point(p.homeRows.indexOf(history))
            p.activate()
            step++
          } else if (step === 3 && !history.checked && !p.busyKey) {
            console.log("PANEL_SYNCED")
            Qt.quit()
          }
        }
      }
    }
  }
}
QML
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software WIDIWIDI_TEST_PANEL=$work
cd build
./widiwidi_tests liveSettings
