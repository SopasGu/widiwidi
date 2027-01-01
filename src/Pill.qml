import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Window {
    id: pill
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    color: "transparent"
    title: "Widiwidi"
    visible: false

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property string line: indicator.line
    readonly property string caption: line.length ? line : qsTr("Listening")

    // Insets, disc, and gap. The caption width is the rest, so the window stays capped.
    readonly property int inset: 16
    readonly property int gap: 8
    readonly property int disc: 6
    readonly property int chrome: inset * 2 + disc + gap

    height: 40
    width: Math.min(640, Math.max(160, captionText.implicitWidth + chrome))

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: theme.background
        border.width: 1
        border.color: theme.colors.selection
        antialiasing: true

        Row {
            anchors.centerIn: parent
            spacing: pill.gap

            Rectangle {
                width: pill.disc
                height: pill.disc
                radius: width / 2
                color: theme.accent
                antialiasing: true
                anchors.verticalCenter: parent.verticalCenter
            }

            Label {
                id: captionText
                textFormat: Text.PlainText
                text: pill.caption
                color: theme.foreground
                font.pixelSize: 14
                elide: Text.ElideRight
                width: Math.min(implicitWidth, 640 - pill.chrome)
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }
}
