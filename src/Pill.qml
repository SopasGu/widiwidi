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

    width: Math.min(640, Math.max(160, captionText.implicitWidth + 48))
    height: 44

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: theme.background
        border.color: theme.accent
        border.width: 2

        Row {
            anchors.centerIn: parent
            spacing: 10

            Rectangle {
                width: 10
                height: 10
                radius: 5
                anchors.verticalCenter: parent.verticalCenter
                color: indicator.phase === "recording" ? theme.accent : theme.foreground
            }

            Label {
                id: captionText
                text: pill.caption
                color: theme.foreground
                font.pixelSize: 15
                elide: Text.ElideRight
                width: Math.min(560, implicitWidth)
            }
        }
    }
}
