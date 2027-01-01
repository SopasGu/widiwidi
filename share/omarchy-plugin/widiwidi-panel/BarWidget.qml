import QtQuick
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui

BarWidget {
  id: root
  moduleName: "widiwidi.panel"
  implicitWidth: button.implicitWidth
  implicitHeight: button.implicitHeight

  // The transcript stays in the panel. The bar is the talking-hand mark, lit while recording.
  property bool followFile: true
  property string settingsRevision: ""
  property string phase: "idle"
  property string lastLine: ""
  property string partial: ""
  property string languageName: "auto"
  property string microphoneName: "default"
  property string downloadName: ""
  property string statusError: ""
  property bool opened: false
  property bool popoutSwitchClosing: false

  readonly property string statusPath: (Quickshell.env("WIDIWIDI_RUNTIME") || ((Quickshell.env("XDG_RUNTIME_DIR") || "/tmp") + "/widiwidi")) + "/status.json"

  function open() { opened = true }
  function close() { opened = false }
  function toggle() { opened = !opened }

  function closeForPopoutSwitch() {
    popoutSwitchClosing = true
    close()
    Qt.callLater(function() { root.popoutSwitchClosing = false })
  }

  function switchPanel(direction) {
    if (bar && typeof bar.switchPanelFrom === "function") return bar.switchPanelFrom(root, direction)
    return false
  }

  function applyStatus(text) {
    if (!followFile || !text) return
    var object = null
    try { object = JSON.parse(text) } catch (error) { return }
    if (!object) return
    settingsRevision = String(object.settingsRevision || "")
    phase = String(object.phase || "idle")
    var last = object.last || {}
    lastLine = last.text ? String(last.text).slice(0, 2000) : ""
    partial = object.partial ? String(object.partial).slice(0, 500) : ""
    languageName = String(object.language || "auto")
    microphoneName = object.microphone ? String(object.microphone) : "default"
    downloadName = object.download ? String(object.download).slice(0, 80) : ""
    statusError = object.error ? String(object.error).slice(0, 200) : ""
  }

  function inject() {
    var target = panelLoader.item
    if (!target) return
    target.bar = root.bar
    target.anchorItem = button
    target.host = root
  }

  Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  FileView {
    id: reader
    path: root.statusPath
    printErrors: false
    preload: false
    blockAllReads: true
  }
  FileView {
    path: root.statusPath
    watchChanges: true
    printErrors: false
    preload: false
    onFileChanged: {
      reload()
      reader.reload()
      root.applyStatus(reader.text())
    }
  }
  readonly property string watched: reader.text()
  onWatchedChanged: applyStatus(watched)
  Component.onCompleted: {
    reader.reload()
    applyStatus(reader.text())
    inject()
  }
  onBarChanged: inject()

  Loader {
    id: panelLoader
    active: true
    source: Qt.resolvedUrl("Panel.qml")
    visible: false
    onLoaded: {
      root.inject()
      Qt.callLater(root.inject)
    }
  }

  BarIconButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    tooltipText: strings.t("tooltip")
    active: root.phase === "recording"
    iconComponent: Component {
      HandIcon {
        iconSize: button.iconSize
        color: button.active && button.useActiveColor ? button.activeColor : button.foreground
      }
    }
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.LeftButton) root.toggle()
    }
  }
}
