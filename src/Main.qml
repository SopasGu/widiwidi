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
    font.pixelSize: 14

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
            spacing: 24

            ColumnLayout {
                Layout.preferredWidth: 200
                Layout.fillHeight: true
                spacing: 4

                Row {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 36
                    Layout.bottomMargin: 12
                    spacing: 12

                    Image {
                        width: 36
                        height: 36
                        source: "qrc:/widiwidi.svg"
                        sourceSize.width: 36
                        sourceSize.height: 36
                        fillMode: Image.PreserveAspectFit
                        cache: true
                        asynchronous: false
                        mipmap: false
                    }

                    Label {
                        height: 36
                        text: "Widiwidi"
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    Rectangle {
                        implicitWidth: 8
                        implicitHeight: 8
                        Layout.preferredWidth: 8
                        Layout.preferredHeight: 8
                        Layout.alignment: Qt.AlignVCenter
                        radius: width / 2
                        antialiasing: true
                        color: !backend.connected ? theme.colors.selection
                                                 : backend.ready ? theme.accent : theme.foreground
                    }
                    Label {
                        objectName: "readiness"
                        text: !backend.connected ? qsTr("The dictation service is not running")
                                                 : backend.ready ? qsTr("Ready") : qsTr("Starting")
                        color: theme.foreground
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 12
                    spacing: 8

                    Rectangle {
                        implicitWidth: 8
                        implicitHeight: 8
                        Layout.preferredWidth: 8
                        Layout.preferredHeight: 8
                        Layout.alignment: Qt.AlignVCenter
                        radius: width / 2
                        antialiasing: true
                        color: backend.phase === "recording" ? theme.accent : theme.colors.selection
                    }
                    Label {
                        objectName: "phase"
                        text: backend.phase === "recording" ? qsTr("Recording") : qsTr("Idle")
                        color: theme.foreground
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }

                AccentButton {
                    objectName: "navLanguage"
                    text: qsTr("Language")
                    highlighted: pages.currentIndex === 0
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    onClicked: win.showPage(0)
                }
                AccentButton {
                    objectName: "navMicrophone"
                    text: qsTr("Microphone")
                    highlighted: pages.currentIndex === 1
                    Layout.fillWidth: true
                    onClicked: win.showPage(1)
                }
                AccentButton {
                    objectName: "navVocabulary"
                    text: qsTr("Vocabulary")
                    highlighted: pages.currentIndex === 2
                    Layout.fillWidth: true
                    onClicked: win.showPage(2)
                }
                AccentButton {
                    objectName: "navHistory"
                    text: qsTr("History")
                    highlighted: pages.currentIndex === 3
                    Layout.fillWidth: true
                    onClicked: win.showPage(3)
                }
                Item { Layout.fillHeight: true }
            }

            StackLayout {
                id: pages
                Layout.fillWidth: true
                Layout.fillHeight: true

                ColumnLayout {
                    spacing: 8
                    Label {
                        objectName: "pageTitle"
                        text: qsTr("Language")
                        font.pixelSize: 22
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        verticalAlignment: Text.AlignVCenter
                        Layout.preferredHeight: 36
                        Layout.fillWidth: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("Download a pack only when you choose that language. English is the en-ru-uk pack.")
                    }
                    Label {
                        visible: backend.loadedPack.length > 0
                        color: theme.foreground
                        font.pixelSize: 13
                        text: qsTr("Pack: %1").arg(backend.loadedPack)
                    }
                    Label {
                        objectName: "lastDictation"
                        visible: backend.historyEnabled && backend.lastText.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        font.pixelSize: 13
                        text: qsTr("Last dictation: %1").arg(backend.lastText)
                    }
                    Flickable {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.topMargin: 4
                        contentWidth: width
                        contentHeight: languageColumn.implicitHeight
                        clip: true
                        pixelAligned: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickableDirection: Flickable.VerticalFlick
                        Column {
                            id: languageColumn
                            width: parent.width
                            spacing: 2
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
                    spacing: 8
                    Label {
                        text: qsTr("Microphone")
                        font.pixelSize: 22
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        verticalAlignment: Text.AlignVCenter
                        Layout.preferredHeight: 36
                        Layout.fillWidth: true
                    }
                    CheckBox {
                        objectName: "keepAwake"
                        text: qsTr("Keep the microphone awake")
                        checked: backend.keepMicrophoneReady
                        leftPadding: 0
                        rightPadding: 0
                        topPadding: 4
                        bottomPadding: 4
                        spacing: 10
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.keepMicrophoneReady) backend.setFlag("keepMicrophoneReady", checked)
                    }
                    Label {
                        visible: backend.battery
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        font.pixelSize: 13
                        text: qsTr("On a laptop, an open microphone blocks audio suspend.")
                    }
                    CheckBox {
                        objectName: "autoPaste"
                        text: qsTr("Auto-paste")
                        checked: backend.autoPaste
                        leftPadding: 0
                        rightPadding: 0
                        topPadding: 4
                        bottomPadding: 4
                        spacing: 10
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.autoPaste) backend.setFlag("autoPasteEnabled", checked)
                    }
                    CheckBox {
                        objectName: "soundEffects"
                        text: qsTr("Sound effects")
                        checked: backend.soundEffects
                        leftPadding: 0
                        rightPadding: 0
                        topPadding: 4
                        bottomPadding: 4
                        spacing: 10
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.soundEffects) backend.setFlag("enableSoundEffects", checked)
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 28
                        spacing: 12
                        Label { text: qsTr("Volume"); color: theme.foreground }
                        Slider {
                            id: volumeSlider
                            objectName: "volume"
                            Layout.fillWidth: true
                            implicitHeight: 28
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
                        leftPadding: 0
                        rightPadding: 0
                        topPadding: 4
                        bottomPadding: 4
                        spacing: 10
                        Material.roundedScale: theme.radius
                        onToggled: if (checked !== backend.showIndicator) backend.setFlag("showRecordingIndicator", checked)
                    }
                    CheckBox {
                        objectName: "launchAtLogin"
                        text: qsTr("Launch at login")
                        checked: backend.launchAtLogin
                        leftPadding: 0
                        rightPadding: 0
                        topPadding: 4
                        bottomPadding: 4
                        spacing: 10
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
                        Layout.topMargin: 4
                        contentWidth: width
                        contentHeight: micColumn.implicitHeight
                        clip: true
                        pixelAligned: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickableDirection: Flickable.VerticalFlick
                        Column {
                            id: micColumn
                            width: parent.width
                            spacing: 2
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
                    spacing: 8
                    Label {
                        text: qsTr("Vocabulary")
                        font.pixelSize: 22
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        verticalAlignment: Text.AlignVCenter
                        Layout.preferredHeight: 36
                        Layout.fillWidth: true
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("Replacements change the finished text. They are not acoustic hints.")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        spacing: 8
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
                            Layout.alignment: Qt.AlignVCenter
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
                        visible: text.length > 0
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
                        pixelAligned: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickableDirection: Flickable.VerticalFlick
                        Column {
                            id: ruleColumn
                            width: parent.width
                            spacing: 2
                            Repeater {
                                model: backend.replacements
                                delegate: RowLayout {
                                    required property var modelData
                                    width: ruleColumn.width
                                    spacing: 8
                                    Label {
                                        objectName: "rule-" + modelData.from
                                        Layout.fillWidth: true
                                        color: theme.foreground
                                        textFormat: Text.PlainText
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
                    spacing: 8
                    Label {
                        text: qsTr("History")
                        font.pixelSize: 22
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        verticalAlignment: Text.AlignVCenter
                        Layout.preferredHeight: 36
                        Layout.fillWidth: true
                    }
                    CheckBox {
                        objectName: "historyEnabled"
                        text: qsTr("Save dictation history")
                        checked: backend.historyEnabled
                        leftPadding: 0
                        onToggled: if (checked !== backend.historyEnabled) backend.setFlag("historyEnabled", checked)
                    }
                    Label {
                        visible: !backend.historyEnabled
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        text: qsTr("New dictations and retry audio are never saved while off. Existing entries keep their expiry dates.")
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        spacing: 8
                        TextField {
                            id: retentionField
                            objectName: "retentionField"
                            Layout.preferredWidth: 320
                            Layout.fillWidth: true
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
                            Layout.alignment: Qt.AlignVCenter
                            onClicked: backend.setRetention(Number(retentionField.text), true)
                        }
                        AccentButton {
                            objectName: "clearHistory"
                            text: qsTr("Delete history")
                            Layout.alignment: Qt.AlignVCenter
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
                        font.pixelSize: 13
                        text: qsTr("Retention in seconds. The default is 48 hours (172800). Zero keeps history until you delete it.")
                    }
                    Label {
                        objectName: "notice"
                        visible: text.length > 0
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        color: theme.foreground
                        textFormat: Text.PlainText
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
                        pixelAligned: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickableDirection: Flickable.VerticalFlick
                        Column {
                            id: historyColumn
                            width: parent.width
                            spacing: 10
                            Repeater {
                                model: backend.history
                                delegate: RowLayout {
                                    required property var modelData
                                    width: historyColumn.width
                                    spacing: 8
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        Label {
                                            color: theme.foreground
                                            textFormat: Text.PlainText
                                            text: modelData.failed ? qsTr("Failed") : (modelData.text || "")
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            color: theme.foreground
                                            font.pixelSize: 13
                                            text: new Date(modelData.createdAt).toLocaleString(Qt.locale(translator.language), Locale.ShortFormat)
                                        }
                                    }
                                    AccentButton {
                                        visible: modelData.failed && backend.historyEnabled
                                        text: qsTr("Retry")
                                        Layout.alignment: Qt.AlignVCenter
                                        onClicked: backend.retryHistory(modelData.id)
                                    }
                                    AccentButton {
                                        text: qsTr("Delete")
                                        Layout.alignment: Qt.AlignVCenter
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
        padding: 20
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        Material.elevation: 0
        Material.roundedScale: theme.radius
        enter: Transition {}
        exit: Transition {}
        Overlay.modal: Item {}
        Overlay.modeless: Item {}
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            border.width: 1
            radius: theme.radius
            antialiasing: theme.radius > 0
        }
        ColumnLayout {
            spacing: 6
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
                    spacing: 16
                    Label {
                        Layout.preferredWidth: 140
                        textFormat: Text.PlainText
                        text: modelData.keys
                        color: theme.accent
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                    }
                    Label {
                        textFormat: Text.PlainText
                        text: modelData.action
                        color: theme.foreground
                    }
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
        padding: 20
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        Material.elevation: 0
        Material.roundedScale: theme.radius
        enter: Transition {}
        exit: Transition {}
        Overlay.modal: Item {}
        Overlay.modeless: Item {}
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            border.width: 1
            radius: theme.radius
            antialiasing: theme.radius > 0
        }
        ColumnLayout {
            spacing: 12
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            Label {
                text: confirm.question
                color: theme.foreground
                font.pixelSize: 18
                font.weight: Font.DemiBold
            }
            Label {
                text: qsTr("This cannot be undone.")
                color: theme.foreground
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 4
                spacing: 8
                Item { Layout.fillWidth: true }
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
