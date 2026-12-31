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

  property bool followFile: true
  property string phase: "idle"
  property string lastLine: ""
  property string languageName: "auto"
  property string microphoneName: "default"
  property bool popupOpen: false

  readonly property string statusPath: (Quickshell.env("XDG_RUNTIME_DIR") || "/tmp") + "/widiwidi/status.json"
  readonly property string barLabel: {
    if (phase === "recording") return strings.t("phase.recording")
    var line = lastLine || ""
    if (line.length > 28) line = line.slice(0, 27) + "…"
    return line.length ? line : strings.t("phase.idle")
  }

  function close() { popupOpen = false }

  function applyStatus(text) {
    if (!followFile || !text) return
    try {
      var object = JSON.parse(text)
      phase = String(object.phase || "idle")
      var last = object.last || {}
      lastLine = last.text ? String(last.text).slice(0, 200) : ""
      languageName = String(object.language || "auto")
      microphoneName = String(object.microphone || "default")
    } catch (error) {}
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

  WidgetButton {
    id: button
    anchors.fill: parent
    bar: root.bar
    text: (root.phase === "recording" ? "● " : "") + root.barLabel
    tooltipText: strings.t("tooltip")
    active: root.phase === "recording"
    onPressed: function(mouseButton) {
      if (mouseButton === Qt.LeftButton) root.popupOpen = !root.popupOpen
    }
  }

  PopupCard {
    id: popup
    anchorItem: root
    bar: root.bar
    owner: root
    open: root.popupOpen
    contentWidth: popup.fittedContentWidth(Style.space(280))
    contentHeight: popup.fittedContentHeight(column.implicitHeight)

    Column {
      id: column
      width: parent.width
      spacing: Style.space(4)

      PlainText {
        width: parent.width
        font.bold: true
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        text: root.phase === "recording" ? strings.t("phase.recording") : strings.t("phase.idle")
      }
      PlainText {
        width: parent.width
        visible: text.length > 0
        text: root.lastLine
      }
      PlainText {
        width: parent.width
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        text: strings.t("language").arg(root.languageName)
      }
      PlainText {
        width: parent.width
        wrapMode: Text.NoWrap
        elide: Text.ElideRight
        text: strings.t("microphone").arg(root.microphoneName)
      }
      Button {
        text: strings.t("settings")
        onClicked: {
          root.close()
          if (root.bar) root.bar.run("widiwidi settings")
        }
      }
    }
  }
}
