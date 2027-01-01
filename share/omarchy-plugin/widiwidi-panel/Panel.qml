import QtQuick
import QtQuick.Controls
import Quickshell
import Quickshell.Io
import qs.Commons
import qs.Commons as Commons
import qs.Ui

// Settings menu for the bar icon. One Process, because Quickshell cannot run
// two commands at once. Values go to the widiwidi CLI as an argv array.
Item {
  id: root

  property QtObject bar: null
  property Item anchorItem: null
  property var host: null

  readonly property color foreground: bar && bar.foreground ? bar.foreground : Commons.Color.foreground
  readonly property color urgent: bar && bar.urgent ? bar.urgent : Commons.Color.urgent
  readonly property color dim: Qt.darker(foreground, 1.4)
  readonly property string fontFamily: bar && bar.fontFamily ? bar.fontFamily : Style.font.family
  readonly property color hoverFill: Style.hoverFillFor(foreground, Commons.Color.accent)
  readonly property color selectedFill: Style.selectedFillFor(foreground, Commons.Color.accent)
  readonly property string bin: "widiwidi"
  readonly property string backGlyph: Commons.I18n.rightToLeft ? "󰅂" : "󰅁"
  readonly property string forwardGlyph: Commons.I18n.rightToLeft ? "󰅁" : "󰅂"

  property string page: "home"
  property bool cursorOn: false
  property int cursorIndex: 0
  property bool settingsLoaded: false
  property bool pageLoading: false
  property string loadFor: ""
  property string notice: ""
  property string busyKey: ""
  property string busyId: ""
  property bool openRefreshDone: false

  property bool historyEnabled: false
  property bool autoPaste: false
  property bool sounds: false
  property bool indicator: false
  property bool launch: false
  property bool keepAwake: false
  property var languages: []
  property var devices: []
  property var replacements: []
  property var historyItems: []

  readonly property string shownLine: {
    if (!host) return ""
    if (host.phase === "recording" && host.partial) return host.partial
    return host.lastLine || ""
  }

  readonly property var homeRows: {
    var language = strings.language
    var catalog = strings.strings
    var code = host ? host.languageName : "auto"
    var mic = host ? host.microphoneName : "default"
    return [
      root.row("language", "󰗊", strings.t("language"), root.languageLabel(code), { drill: true }),
      root.row("microphone", "󰍬", strings.t("microphone"), root.microphoneLabel(mic), { drill: true }),
      root.row("toggle", "\u{F0612}", strings.t("autoPaste"), "", { toggle: true, key: "autoPasteEnabled", checked: autoPaste }),
      root.row("toggle", "󰕾", strings.t("sounds"), "", { toggle: true, key: "enableSoundEffects", checked: sounds }),
      root.row("toggle", "󰻂", strings.t("indicator"), "", { toggle: true, key: "showRecordingIndicator", checked: indicator }),
      root.row("toggle", "󰐥", strings.t("launch"), "", { toggle: true, key: "launchAtLogin", checked: launch }),
      root.row("toggle", "󰤄", strings.t("keepAwake"), "", { toggle: true, key: "keepMicrophoneReady", checked: keepAwake }),
      root.row("vocabulary", "󰛔", strings.t("vocabulary"), Commons.I18n.formatNumber(replacements.length), { drill: true }),
      root.row("toggle", "󰋚", strings.t("saveHistory"), "", { toggle: true, key: "historyEnabled", checked: historyEnabled }),
      root.row("history", "󰋚", strings.t("history"), "", { drill: true }),
      root.row("settings", "\u{F04D3}", strings.t("allSettings"), "", { drill: true })
    ]
  }

  readonly property var listRows: {
    var language = strings.language
    var catalog = strings.strings
    if (page === "language") return root.languageRows()
    if (page === "microphone") return root.microphoneRows()
    if (page === "vocabulary") return root.vocabularyRows()
    if (page === "history") return root.historyRows()
    return []
  }

  function row(kind, glyph, title, detail, extra) {
    extra = extra || {}
    return {
      kind: kind,
      id: extra.id || "",
      key: extra.key || "",
      glyph: glyph,
      title: title,
      detail: detail || "",
      drill: !!extra.drill,
      toggle: !!extra.toggle,
      checked: !!extra.checked,
      picked: !!extra.picked,
      removable: !!extra.removable
    }
  }

  function languageLabel(code) {
    var id = String(code || "auto")
    if (id === "auto") return strings.t("auto")
    for (var i = 0; i < languages.length; i++) {
      if (String(languages[i].id || "") === id && languages[i].label) return String(languages[i].label)
    }
    return id
  }

  function microphoneLabel(name) {
    var id = String(name || "default")
    if (!id || id === "default") return strings.t("defaultMic")
    for (var i = 0; i < devices.length; i++) {
      if (String(devices[i].name || "") === id && devices[i].description) return String(devices[i].description)
    }
    return id
  }

  function languageRows() {
    var rows = []
    var current = host ? String(host.languageName || "auto") : "auto"
    for (var i = 0; i < languages.length; i++) {
      var option = languages[i]
      var id = String(option.id || "")
      if (!id) continue
      rows.push(root.row("language", "󰗊", id === "auto" ? strings.t("auto") : String(option.label || id), option.installed ? "" : strings.t("notInstalled"), { id: id, picked: id === current }))
    }
    return rows
  }

  function microphoneRows() {
    var current = host ? String(host.microphoneName || "default") : "default"
    var rows = [root.row("microphone", "󰍬", strings.t("defaultMic"), "", { id: "default", picked: !current || current === "default" })]
    for (var i = 0; i < devices.length; i++) {
      var device = devices[i]
      if (!device || device.monitor) continue
      var name = String(device.name || "")
      if (!name) continue
      var description = String(device.description || name)
      rows.push(root.row("microphone", "󰍬", description, "", { id: name, picked: name === current }))
    }
    return rows
  }

  function vocabularyRows() {
    var rows = []
    for (var i = 0; i < replacements.length; i++) {
      var rule = replacements[i]
      if (!rule) continue
      var from = String(rule.from || "")
      if (!from) continue
      rows.push(root.row("vocab", "󰛔", from, String(rule.to || ""), { id: from, removable: true }))
    }
    rows.push(root.row("add", "\u{F04D3}", strings.t("addReplacement"), "", { drill: true }))
    return rows
  }

  function historyRows() {
    var rows = []
    for (var i = 0; i < historyItems.length; i++) {
      var item = historyItems[i]
      if (!item) continue
      var text = String(item.text || "")
      var detail = item.failed ? strings.t("failedTake") : String(item.language || "")
      rows.push(root.row("history", "󰋚", text || detail, text ? detail : "", {}))
    }
    return rows
  }

  function safeId(value) {
    var text = String(value || "")
    return /^[A-Za-z0-9_-]{1,64}$/.test(text) ? text : ""
  }

  function safeArg(value) {
    var text = String(value || "")
    if (!text || text.length > 300 || text.charAt(0) === "-") return ""
    for (var i = 0; i < text.length; i++) {
      var code = text.charCodeAt(i)
      if (code < 32 || code === 127) return ""
    }
    return text
  }

  function failText(object) {
    var message = object && object.error ? String(object.error) : ""
    return message ? message.slice(0, 200) : strings.t("failed")
  }

  function enqueue(argv, done) { cli.enqueue(argv, done) }

  function applyFlags(object) {
    settingsLoaded = true
    historyEnabled = !!object.historyEnabled
    autoPaste = !!object.autoPasteEnabled
    sounds = !!object.enableSoundEffects
    indicator = !!object.showRecordingIndicator
    if (typeof object.launchAtLogin === "boolean") launch = object.launchAtLogin
    keepAwake = !!object.keepMicrophoneReady
    if (Array.isArray(object.replacements)) replacements = object.replacements
    if (host && host.followFile) {
      if (object.language) host.languageName = String(object.language)
      host.microphoneName = object.microphone ? String(object.microphone) : "default"
    }
  }

  function applyGeneral(object) {
    if (!object || object.ok === false) {
      if (!settingsLoaded) notice = failText(object)
      return
    }
    applyFlags(object)
  }

  function applyLanguages(object) {
    if (!object || object.ok === false) return
    languages = Array.isArray(object.options) ? object.options : []
    if (host && host.followFile && object.language) host.languageName = String(object.language)
  }

  function applyAudio(object) {
    if (!object || object.ok === false) return
    devices = Array.isArray(object.devices) ? object.devices : []
    // Only general.show and writes supply toggle state. An audio query can
    // finish after a newer preference change.
  }

  function refresh() {
    enqueue([bin, "general", "show"], function(code, object) { root.applyGeneral(object) })
    enqueue([bin, "language", "show"], function(code, object) { root.applyLanguages(object) })
    enqueue([bin, "audio", "show"], function(code, object) { root.applyAudio(object) })
  }

  function syncOpen() {
    if (!host || !host.opened) {
      openRefreshDone = false
      return
    }
    if (openRefreshDone) return
    openRefreshDone = true
    page = "home"
    loadFor = "home"
    pageLoading = false
    cursorOn = false
    cursorIndex = 0
    notice = ""
    refresh()
  }

  function goHome() {
    page = "home"
    loadFor = "home"
    pageLoading = false
    cursorOn = false
    cursorIndex = 0
  }

  function openPage(name) {
    page = name
    cursorOn = false
    cursorIndex = 0
    if (name === "language") loadLanguages()
    else if (name === "microphone") loadMicrophones()
    else if (name === "history") loadHistory()
  }

  function loadLanguages() {
    loadFor = "language"
    pageLoading = languages.length === 0
    enqueue([bin, "language", "show"], function(code, object) {
      if (root.loadFor !== "language") return
      root.pageLoading = false
      if (!object || object.ok === false) {
        root.notice = root.failText(object)
        return
      }
      root.applyLanguages(object)
    })
  }

  function loadMicrophones() {
    loadFor = "microphone"
    pageLoading = devices.length === 0
    enqueue([bin, "audio", "show"], function(code, object) {
      if (root.loadFor !== "microphone") return
      root.pageLoading = false
      if (!object || object.ok === false) {
        root.notice = root.failText(object)
        return
      }
      root.applyAudio(object)
    })
  }

  function loadHistory() {
    loadFor = "history"
    pageLoading = historyItems.length === 0
    enqueue([bin, "history", "list", "--limit", "20"], function(code, object) {
      if (root.loadFor !== "history") return
      root.pageLoading = false
      if (!object || object.ok === false) {
        root.notice = root.failText(object)
        return
      }
      root.historyItems = Array.isArray(object.items) ? object.items : []
    })
  }

  function point(index) {
    cursorOn = true
    cursorIndex = index
  }

  function moveBy(delta) {
    var count = page === "home" ? homeRows.length : listRows.length
    if (count <= 0) return
    var next = cursorIndex + delta
    if (next < 0) next = count - 1
    if (next >= count) next = 0
    cursorIndex = next
  }

  function currentRow() {
    var rows = page === "home" ? homeRows : listRows
    if (cursorIndex < 0 || cursorIndex >= rows.length) return null
    return rows[cursorIndex]
  }

  function activate() {
    if (!cursorOn || busyKey) return
    var entry = currentRow()
    if (!entry) return
    if (entry.kind === "toggle") {
      if (settingsLoaded) toggleKey(entry.key)
      return
    }
    if (entry.kind === "language" && page === "home") { openPage("language"); return }
    if (entry.kind === "language") { chooseLanguage(entry.id); return }
    if (entry.kind === "microphone" && page === "home") { openPage("microphone"); return }
    if (entry.kind === "microphone") { chooseMicrophone(entry.id); return }
    if (entry.kind === "vocabulary") { openPage("vocabulary"); return }
    if (entry.kind === "history" && page === "home") { openPage("history"); return }
    if (entry.kind === "settings") { openFullSettings(""); return }
    if (entry.kind === "add") { openFullSettings("vocabulary"); return }
  }

  function toggleKey(key) {
    if (!key || busyKey) return
    var current = key === "historyEnabled" ? historyEnabled
      : key === "autoPasteEnabled" ? autoPaste
      : key === "enableSoundEffects" ? sounds
      : key === "showRecordingIndicator" ? indicator
      : key === "launchAtLogin" ? launch
      : keepAwake
    busyKey = key
    busyId = key
    notice = ""
    enqueue([bin, "general", "set", key, current ? "false" : "true"], function(code, object) {
      if (root.busyKey === key) { root.busyKey = ""; root.busyId = "" }
      if (!object || object.ok === false) {
        root.notice = root.failText(object)
        return
      }
      root.applyFlags(object)
    })
  }

  function chooseLanguage(id) {
    var token = safeId(id)
    if (!token || busyKey) return
    busyKey = "language"
    busyId = token
    notice = ""
    enqueue([bin, "language", "set", token], function(code, object) {
      if (root.busyKey === "language") { root.busyKey = ""; root.busyId = "" }
      if (!object || object.ok === false) {
        root.notice = root.failText(object)
        return
      }
      if (root.host) root.host.languageName = String(object.language || token)
      root.loadLanguages()
    })
  }

  function chooseMicrophone(id) {
    var token = safeArg(id)
    if (!token || busyKey) return
    busyKey = "microphone"
    busyId = token
    notice = ""
    enqueue([bin, "audio", "select", token], function(code, object) {
      if (root.busyKey === "microphone") { root.busyKey = ""; root.busyId = "" }
      if (!object || object.ok === false) {
        root.notice = root.failText(object)
        return
      }
      if (root.host) root.host.microphoneName = object.microphone ? String(object.microphone) : token
    })
  }

  function removeCurrent() {
    if (page !== "vocabulary" || !cursorOn || busyKey) return
    var entry = currentRow()
    if (!entry || entry.kind !== "vocab") return
    var from = safeArg(entry.id)
    if (!from) return
    busyKey = "vocab"
    busyId = from
    notice = ""
    enqueue([bin, "vocab", "remove", from], function(code, object) {
      if (root.busyKey === "vocab") { root.busyKey = ""; root.busyId = "" }
      if (!object || object.ok === false) {
        root.notice = root.failText(object)
        return
      }
      root.replacements = Array.isArray(object.replacements) ? object.replacements : []
    })
  }

  function openFullSettings(which) {
    var args = [bin, "settings"]
    if (which) args.push(which)
    if (host) host.close()
    Quickshell.execDetached(args)
  }

  onHomeRowsChanged: {
    if (page === "home" && cursorIndex >= homeRows.length) cursorIndex = Math.max(0, homeRows.length - 1)
  }
  onListRowsChanged: {
    if (page !== "home" && cursorIndex >= listRows.length) cursorIndex = Math.max(0, listRows.length - 1)
  }
  onHostChanged: syncOpen()
  Component.onCompleted: syncOpen()

  Connections {
    target: root.host
    enabled: root.host !== null
    function onOpenedChanged() { root.syncOpen() }
    function onSettingsRevisionChanged() {
      if (!root.host || !root.host.opened) return
      root.enqueue([root.bin, "general", "show"], function(code, object) { root.applyGeneral(object) })
      if (root.page === "language") root.loadLanguages()
    }
  }

  Translations { id: strings; directory: Qt.resolvedUrl("i18n") }

  Process {
    id: cli
    property var queue: []
    property var job: null
    property string buffer: ""

    stdout: SplitParser {
      onRead: function(line) { cli.buffer += line + "\n" }
    }

    function enqueue(argv, done) {
      var next = queue.slice()
      next.push({ argv: argv, done: done })
      queue = next
      pump()
    }

    function pump() {
      if (job || running || queue.length === 0) return
      var next = queue.slice()
      job = next.shift()
      queue = next
      buffer = ""
      command = job.argv
      running = true
    }

    onExited: function(exitCode) {
      var finished = job
      var text = buffer
      job = null
      buffer = ""
      var object = null
      try { object = JSON.parse(text) } catch (error) { object = null }
      if (finished && finished.done) finished.done(exitCode, object)
      pump()
    }
  }

  component MenuRow: CursorSurface {
    id: row

    property int rowIndex: 0
    property string modelId: ""
    property string glyph: ""
    property string title: ""
    property string detail: ""
    property bool drill: false
    property bool toggle: false
    property bool checked: false
    property bool picked: false
    property bool removable: false
    property bool busy: false

    hasCursor: root.cursorOn && root.cursorIndex === rowIndex
    current: picked
    foreground: root.foreground
    fill: root.hoverFill
    currentFill: root.selectedFill
    implicitHeight: inner.implicitHeight + Style.space(12)

    HoverHandler {
      id: rowHover
      onHoveredChanged: if (hovered) root.point(row.rowIndex)
    }

    MouseArea {
      anchors.fill: parent
      cursorShape: Qt.PointingHandCursor
      onClicked: {
        root.point(row.rowIndex)
        root.activate()
      }
    }

    Item {
      id: inner
      anchors.left: parent.left
      anchors.right: parent.right
      anchors.verticalCenter: parent.verticalCenter
      anchors.leftMargin: Style.space(10)
      anchors.rightMargin: Style.space(10)
      implicitHeight: Math.max(glyphText.implicitHeight, labels.implicitHeight, trailing.implicitHeight)

      Text {
        id: glyphText
        textFormat: Text.PlainText
        text: row.glyph
        color: root.foreground
        font.family: root.fontFamily
        font.pixelSize: Style.font.title
        width: Style.space(28)
        horizontalAlignment: Text.AlignHCenter
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
      }

      Column {
        id: labels
        anchors.left: glyphText.right
        anchors.leftMargin: Style.space(8)
        anchors.right: trailing.left
        anchors.rightMargin: trailing.visible ? Style.space(8) : 0
        anchors.verticalCenter: parent.verticalCenter
        spacing: Style.space(1)

        Text {
          textFormat: Text.PlainText
          width: parent.width
          text: row.title
          color: root.foreground
          font.family: root.fontFamily
          font.pixelSize: Style.font.body
          font.bold: row.picked
          elide: Text.ElideRight
          maximumLineCount: 1
        }
        Text {
          textFormat: Text.PlainText
          width: parent.width
          visible: row.detail !== "" || row.busy
          text: row.busy ? strings.t("loading") : row.detail
          color: root.dim
          font.family: root.fontFamily
          font.pixelSize: Style.font.caption
          elide: Text.ElideRight
          maximumLineCount: 1
        }
      }

      Row {
        id: trailing
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: Style.space(6)
        visible: row.toggle || row.drill || removeButton.visible

        PanelActionButton {
          id: removeButton
          visible: row.removable && (rowHover.hovered || row.hasCursor)
          iconText: "󰩺"
          tooltipText: strings.t("remove")
          foreground: root.foreground
          hoverColor: root.urgent
          fontFamily: root.fontFamily
          onClicked: {
            root.point(row.rowIndex)
            root.removeCurrent()
          }
        }

        ToggleSwitch {
          visible: row.toggle
          checked: row.checked
          busy: row.busy
          interactive: false
          cursorRing: false
          foreground: root.foreground
        }

        Text {
          visible: row.drill
          textFormat: Text.PlainText
          text: root.forwardGlyph
          color: root.dim
          font.family: root.fontFamily
          font.pixelSize: Style.font.body
        }
      }
    }
  }

  KeyboardPanel {
    id: panel
    anchorItem: root.anchorItem
    owner: root.host
    bar: root.bar
    open: !!(root.host && root.host.opened && root.anchorItem && root.bar)
    focusTarget: panel.loadedContent
    contentWidth: panel.fittedContentWidth(Style.space(380))
    contentHeight: panel.fittedContentHeight(panel.loadedContentHeight, Style.space(760))

    content: PanelKeyCatcher {
      id: keys
      anchors.fill: parent
      implicitHeight: column.implicitHeight
      onMoveRequested: function(dx, dy) {
        if (dx < 0 && root.page !== "home") { root.goHome(); return }
        if (!root.cursorOn) { root.cursorOn = true; return }
        if (dy === 0) return
        root.moveBy(dy)
        if (root.page !== "home" && list.count > 0) list.positionViewAtIndex(root.cursorIndex, ListView.Contain)
      }
      onActivateRequested: root.activate()
      onCloseRequested: {
        if (root.page !== "home") root.goHome()
        else if (root.host) root.host.close()
      }
      onDeleteRequested: root.removeCurrent()
      onTabRequested: function(direction) {
        if (root.host) root.host.switchPanel(direction)
      }

      Column {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        spacing: Style.space(14)

        Item {
          width: parent.width
          implicitHeight: Math.max(heroIcon.implicitHeight, heroLabels.implicitHeight)

          Item {
            id: heroIcon
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: root.page === "home" ? hand.implicitWidth : backMark.implicitWidth
            height: root.page === "home" ? hand.implicitHeight : backMark.implicitHeight

            HandIcon {
              id: hand
              visible: root.page === "home"
              iconSize: Style.font.display
              color: root.host && root.host.phase === "recording" ? root.urgent : root.foreground

              Behavior on color { ColorAnimation { duration: Style.duration(180) } }
            }

            Text {
              id: backMark
              visible: root.page !== "home"
              textFormat: Text.PlainText
              text: root.backGlyph
              color: root.foreground
              font.family: root.fontFamily
              font.pixelSize: Style.font.display
            }
          }

          MouseArea {
            anchors.centerIn: heroIcon
            width: Math.max(heroIcon.implicitWidth, Style.space(36))
            height: Math.max(heroIcon.implicitHeight, Style.space(36))
            enabled: root.page !== "home"
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
            onClicked: root.goHome()
          }

          Column {
            id: heroLabels
            anchors.left: heroIcon.right
            anchors.leftMargin: Style.heroTitleInset(heroIcon.width)
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            spacing: Style.space(2)

            Text {
              width: parent.width
              textFormat: Text.PlainText
              text: {
                var language = strings.language
                if (root.page === "language") return strings.t("language")
                if (root.page === "microphone") return strings.t("microphone")
                if (root.page === "vocabulary") return strings.t("vocabulary")
                if (root.page === "history") return strings.t("history")
                return strings.t("title")
              }
              color: root.foreground
              font.family: root.fontFamily
              font.pixelSize: Style.font.title
              font.bold: true
              elide: Text.ElideRight
            }

            Text {
              width: parent.width
              textFormat: Text.PlainText
              text: {
                var language = strings.language
                if (root.host && root.host.downloadName) return strings.t("phase.downloading")
                if (root.host && root.host.phase === "recording") return strings.t("phase.recording")
                return strings.t("phase.idle")
              }
              color: root.dim
              font.family: root.fontFamily
              font.pixelSize: Style.font.caption
              font.bold: true
              font.letterSpacing: 1.2
              font.capitalization: Font.AllUppercase
              elide: Text.ElideRight
            }
          }
        }

        PlainText {
          width: parent.width
          visible: root.notice !== ""
          text: root.notice
          color: Commons.Color.warning
          font.pixelSize: Style.font.caption
          maximumLineCount: 2
        }

        Column {
          id: homeColumn
          visible: root.page === "home"
          width: parent.width
          spacing: Style.space(8)

          PanelSeparator { foreground: root.foreground }

          PanelSectionHeader {
            text: strings.t("last")
            foreground: root.foreground
            fontFamily: root.fontFamily
            font.capitalization: Font.AllUppercase
            font.letterSpacing: 1.2
          }

          PlainText {
            width: parent.width
            text: root.shownLine || strings.t("empty")
            color: root.shownLine ? root.foreground : root.dim
            maximumLineCount: 4
          }

          PlainText {
            width: parent.width
            visible: !!(root.host && root.host.statusError)
            text: root.host ? root.host.statusError : ""
            color: Commons.Color.warning
            font.pixelSize: Style.font.caption
            maximumLineCount: 2
          }

          PanelSeparator { foreground: root.foreground }

          PanelSectionHeader {
            text: strings.t("settings")
            foreground: root.foreground
            fontFamily: root.fontFamily
            font.capitalization: Font.AllUppercase
            font.letterSpacing: 1.2
          }

          Repeater {
            model: root.homeRows
            MenuRow {
              required property var modelData
              required property int index
              width: homeColumn.width
              rowIndex: index
              modelId: modelData.id || modelData.key || ""
              glyph: modelData.glyph || ""
              title: modelData.title || ""
              detail: modelData.detail || ""
              drill: !!modelData.drill
              toggle: !!modelData.toggle
              checked: !!modelData.checked
              picked: !!modelData.picked
              removable: !!modelData.removable
              busy: root.busyId !== "" && root.busyId === (modelData.key || modelData.id || "")
            }
          }
        }

        Column {
          visible: root.page !== "home"
          width: parent.width
          spacing: Style.space(8)

          PlainText {
            width: parent.width
            visible: root.page === "vocabulary"
            text: strings.t("removeHint")
            color: root.dim
            font.pixelSize: Style.font.caption
          }

          PanelSeparator { foreground: root.foreground }

          PlainText {
            width: parent.width
            visible: root.pageLoading
            text: strings.t("loading")
            color: root.dim
          }

          PlainText {
            width: parent.width
            visible: !root.pageLoading && root.listRows.length === 0
            text: root.page === "history" ? strings.t("emptyHistory") : strings.t("failed")
            color: root.dim
          }

          ListView {
            id: list
            width: parent.width
            height: Math.min(contentHeight, Style.space(420))
            visible: !root.pageLoading && root.listRows.length > 0
            spacing: Style.space(4)
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            interactive: contentHeight > height
            model: root.listRows

            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

            delegate: MenuRow {
              required property var modelData
              required property int index
              width: ListView.view.width
              rowIndex: index
              modelId: modelData.id || modelData.key || ""
              glyph: modelData.glyph || ""
              title: modelData.title || ""
              detail: modelData.detail || ""
              drill: !!modelData.drill
              toggle: !!modelData.toggle
              checked: !!modelData.checked
              picked: !!modelData.picked
              removable: !!modelData.removable
              busy: root.busyId !== "" && root.busyId === (modelData.id || modelData.key || "")
            }
          }
        }
      }
    }
  }
}
