import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 960
    height: 680
    minimumWidth: 720
    minimumHeight: 520
    visible: true
    title: "Widiwidi"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool typing: phraseField.activeFocus || replacementField.activeFocus || previewField.activeFocus || retentionField.activeFocus
    readonly property var pageNames: ["language", "microphone", "vocabulary", "history"]

    function showPage(index) {
        pages.currentIndex = index
    }

    Shortcut { sequence: "F1"; enabled: !win.typing; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+1"; onActivated: win.showPage(0) }
    Shortcut { sequence: "Ctrl+2"; onActivated: win.showPage(1) }
    Shortcut { sequence: "Ctrl+3"; onActivated: win.showPage(2) }
    Shortcut { sequence: "Ctrl+4"; onActivated: win.showPage(3) }
    Shortcut {
        sequence: "Ctrl+Shift+D"
        onActivated: {
            confirm.question = qsTr("Delete every saved dictation?")
            confirm.mode = "clear"
            confirm.historyId = ""
            confirm.open()
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 20

            ColumnLayout {
                Layout.preferredWidth: 200
                Layout.fillHeight: true
                spacing: 8

                Label {
                    text: "Widiwidi"
                    font.pixelSize: 22
                    font.bold: true
                    color: theme.foreground
                }
                Label {
                    objectName: "readiness"
                    text: !backend.connected ? qsTr("The dictation service is not running")
                                             : backend.ready ? qsTr("Ready") : qsTr("Starting")
                    color: theme.foreground
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
                Label {
                    objectName: "phase"
                    text: backend.phase === "recording" ? qsTr("Recording") : qsTr("Idle")
                    color: theme.foreground
                }

                AccentButton { objectName: "navLanguage"; text: qsTr("Language"); highlighted: pages.currentIndex === 0; onClicked: win.showPage(0) }
                AccentButton { objectName: "navMicrophone"; text: qsTr("Microphone"); highlighted: pages.currentIndex === 1; onClicked: win.showPage(1) }
                AccentButton { objectName: "navVocabulary"; text: qsTr("Vocabulary"); highlighted: pages.currentIndex === 2; onClicked: win.showPage(2) }
                AccentButton { objectName: "navHistory"; text: qsTr("History"); highlighted: pages.currentIndex === 3; onClicked: win.showPage(3) }
                Item { Layout.fillHeight: true }
            }

            StackLayout {
                id: pages
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    spacing: 10
                    Label { objectName: "pageTitle"; text: qsTr("Language"); font.pixelSize: 20; color: theme.foreground }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("Download a pack only when you choose that language. English is the en-ru-uk pack.")
                    }
                    Label {
                        visible: backend.loadedPack.length > 0
                        color: theme.foreground
                        text: qsTr("Pack: %1").arg(backend.loadedPack)
                    }
                    Label {
                        objectName: "lastDictation"
                        visible: backend.lastText.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("Last dictation: %1").arg(backend.lastText)
                    }
                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: languageColumn.implicitHeight
                        clip: true
                        Column {
                            id: languageColumn
                            width: parent.width
                            spacing: 4
                            Repeater {
                                model: backend.languages
                                delegate: AccentButton {
                                    required property var modelData
                                    width: languageColumn.width
                                    highlighted: modelData.id === backend.language
                                    objectName: "lang-" + modelData.id
                                    text: (modelData.id === "auto" ? qsTr("Auto") : (modelData.label || modelData.id))
                                          + "  ·  " + (modelData.installed ? qsTr("Installed") : qsTr("Not installed"))
                                    onClicked: backend.setLanguage(modelData.id)
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    spacing: 10
                    Label { text: qsTr("Microphone"); font.pixelSize: 20; color: theme.foreground }
                    CheckBox {
                        objectName: "keepAwake"
                        text: qsTr("Keep the microphone awake")
                        checked: backend.keepMicrophoneReady
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.keepMicrophoneReady) backend.setFlag("keepMicrophoneReady", checked)
                    }
                    Label {
                        visible: backend.battery
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("On a laptop, an open microphone blocks audio suspend.")
                    }
                    CheckBox {
                        objectName: "autoPaste"
                        text: qsTr("Auto-paste")
                        checked: backend.autoPaste
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.autoPaste) backend.setFlag("autoPasteEnabled", checked)
                    }
                    CheckBox {
                        objectName: "soundEffects"
                        text: qsTr("Sound effects")
                        checked: backend.soundEffects
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.soundEffects) backend.setFlag("enableSoundEffects", checked)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: qsTr("Volume"); color: theme.foreground }
                        Slider {
                            id: volumeSlider
                            objectName: "volume"
                            Layout.fillWidth: true
                            from: 0
                            to: 1
                            value: backend.soundVolume
                            onPressedChanged: if (!pressed) backend.setVolume(value)
                        }
                    }
                    CheckBox {
                        objectName: "showIndicator"
                        text: qsTr("Recording indicator")
                        checked: backend.showIndicator
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.showIndicator) backend.setFlag("showRecordingIndicator", checked)
                    }
                    CheckBox {
                        objectName: "launchAtLogin"
                        text: qsTr("Launch at login")
                        checked: backend.launchAtLogin
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.launchAtLogin) backend.setLaunch(checked)
                    }
                    Label {
                        visible: backend.devices.length === 0
                        color: theme.foreground
                        text: qsTr("No microphones reported.")
                    }
                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: micColumn.implicitHeight
                        clip: true
                        Column {
                            id: micColumn
                            width: parent.width
                            spacing: 4
                            AccentButton {
                                width: parent.width
                                objectName: "mic-default"
                                text: qsTr("Default")
                                highlighted: backend.microphone === "default" || backend.microphone.length === 0
                                onClicked: backend.selectMicrophone("default")
                            }
                            Repeater {
                                model: backend.devices
                                delegate: AccentButton {
                                    required property var modelData
                                    width: micColumn.width
                                    visible: !modelData.monitor
                                    text: modelData.description || modelData.name
                                    highlighted: modelData.name === backend.microphone
                                    onClicked: backend.selectMicrophone(modelData.name)
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    spacing: 10
                    Label { text: qsTr("Vocabulary"); font.pixelSize: 20; color: theme.foreground }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("Replacements change the finished text. They are not acoustic hints.")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        TextField {
                            id: phraseField
                            objectName: "phraseField"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Phrase")
                            Material.roundedScale: theme.radius
                            color: theme.foreground
                        }
                        TextField {
                            id: replacementField
                            objectName: "replacementField"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Becomes")
                            Material.roundedScale: theme.radius
                            color: theme.foreground
                        }
                        AccentButton {
                            objectName: "addReplacement"
                            text: qsTr("Add")
                            highlighted: true
                            onClicked: {
                                backend.replace(phraseField.text, replacementField.text)
                                phraseField.text = ""
                                replacementField.text = ""
                            }
                        }
                    }
                    TextField {
                        id: previewField
                        objectName: "previewField"
                        Layout.fillWidth: true
                        placeholderText: qsTr("Preview")
                        Material.roundedScale: theme.radius
                        color: theme.foreground
                        onTextChanged: previewTimer.restart()
                    }
                    Timer {
                        id: previewTimer
                        interval: 200
                        onTriggered: backend.preview(previewField.text)
                    }
                    Label {
                        objectName: "previewOutput"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: backend.previewOutput
                    }
                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: ruleColumn.implicitHeight
                        clip: true
                        Column {
                            id: ruleColumn
                            width: parent.width
                            spacing: 4
                            Repeater {
                                model: backend.replacements
                                delegate: RowLayout {
                                    required property var modelData
                                    width: ruleColumn.width
                                    Label {
                                        objectName: "rule-" + modelData.from
                                        Layout.fillWidth: true
                                        color: theme.foreground
                                        text: modelData.from + " → " + modelData.to
                                        elide: Text.ElideRight
                                    }
                                    AccentButton {
                                        text: qsTr("Remove")
                                        onClicked: backend.removeReplacement(modelData.from)
                                    }
                                }
                            }
                        }
                    }
                }

                ColumnLayout {
                    spacing: 10
                    Label { text: qsTr("History"); font.pixelSize: 20; color: theme.foreground }
                    RowLayout {
                        Layout.fillWidth: true
                        TextField {
                            id: retentionField
                            objectName: "retentionField"
                            Layout.preferredWidth: 320
                            placeholderText: qsTr("Retention in seconds")
                            text: String(backend.retentionSeconds)
                            Material.roundedScale: theme.radius
                            color: theme.foreground
                            inputMethodHints: Qt.ImhDigitsOnly
                            onEditingFinished: backend.setRetention(Number(text), false)
                        }
                        AccentButton {
                            objectName: "confirmRetention"
                            text: qsTr("Confirm shortening retention")
                            visible: backend.needsConfirm
                            highlighted: true
                            onClicked: backend.setRetention(Number(retentionField.text), true)
                        }
                        AccentButton {
                            objectName: "clearHistory"
                            text: qsTr("Delete history")
                            onClicked: {
                                confirm.question = qsTr("Delete every saved dictation?")
                                confirm.mode = "clear"
                                confirm.open()
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("Zero keeps history until you delete it.")
                    }
                    Label {
                        objectName: "notice"
                        visible: text.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: backend.notice === "The dictation service is not running" ? "" : backend.notice
                    }
                    Label {
                        visible: backend.history.length === 0
                        color: theme.foreground
                        text: qsTr("No dictations yet.")
                    }
                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        contentWidth: width
                        contentHeight: historyColumn.implicitHeight
                        clip: true
                        Column {
                            id: historyColumn
                            width: parent.width
                            spacing: 8
                            Repeater {
                                model: backend.history
                                delegate: RowLayout {
                                    required property var modelData
                                    width: historyColumn.width
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Label {
                                            color: theme.foreground
                                            text: modelData.failed ? qsTr("Failed") : (modelData.text || "")
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            color: theme.foreground
                                            text: new Date(modelData.createdAt).toLocaleString(Qt.locale(translator.language), Locale.ShortFormat)
                                        }
                                    }
                                    AccentButton {
                                        visible: modelData.failed
                                        text: qsTr("Retry")
                                        onClicked: backend.retryHistory(modelData.id)
                                    }
                                    AccentButton {
                                        text: qsTr("Delete")
                                        onClicked: {
                                            confirm.question = qsTr("Delete this dictation?")
                                            confirm.mode = "delete"
                                            confirm.historyId = modelData.id
                                            confirm.open()
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        ColumnLayout {
            spacing: 8
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            Repeater {
                model: [
                    { keys: "F1", action: qsTr("Show the shortcuts") },
                    { keys: "Ctrl+Q", action: qsTr("Quit") },
                    { keys: "Ctrl+W", action: qsTr("Close the window") },
                    { keys: "Ctrl+1", action: qsTr("Language page") },
                    { keys: "Ctrl+2", action: qsTr("Microphone page") },
                    { keys: "Ctrl+3", action: qsTr("Vocabulary page") },
                    { keys: "Ctrl+4", action: qsTr("History page") },
                    { keys: "Ctrl+Shift+D", action: qsTr("Delete all history") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24
                    Label {
                        Layout.preferredWidth: 140
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action; color: theme.foreground }
                }
            }
        }
    }

    Popup {
        id: confirm
        objectName: "confirm"
        property string question: ""
        property string mode: ""
        property string historyId: ""
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }
        ColumnLayout {
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            Label { text: confirm.question; color: theme.foreground; font.pixelSize: 18 }
            Label { text: qsTr("This cannot be undone."); color: theme.foreground }
            RowLayout {
                AccentButton {
                    objectName: "confirmCancel"
                    text: qsTr("Cancel")
                    onClicked: confirm.close()
                }
                AccentButton {
                    objectName: "confirmAccept"
                    text: qsTr("Confirm")
                    highlighted: true
                    onClicked: {
                        if (confirm.mode === "clear")
                            backend.clearHistory(true)
                        else if (confirm.mode === "delete")
                            backend.deleteHistory(confirm.historyId, true)
                        confirm.close()
                    }
                }
            }
        }
    }

    Component.onCompleted: {
        const index = win.pageNames.indexOf(initialPage)
        if (index >= 0)
            pages.currentIndex = index
        backend.refresh()
    }
}
