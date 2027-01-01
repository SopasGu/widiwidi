import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Button {
    id: control

    flat: !highlighted
    hoverEnabled: true
    topInset: 0
    bottomInset: 0
    leftPadding: 12
    rightPadding: 12
    topPadding: 0
    bottomPadding: 0
    spacing: 0
    font.pixelSize: 14

    Material.roundedScale: theme.radius
    Material.accent: theme.accent
    Material.foreground: theme.foreground
    Material.background: highlighted ? theme.accent : theme.background
    Material.elevation: 0

    // A highlighted Material button ignores Material.foreground.
    contentItem: Label {
        textFormat: Text.PlainText
        text: control.text
        font: control.font
        color: control.highlighted ? theme.accentForeground : theme.foreground
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        implicitWidth: 64
        implicitHeight: 36
        radius: theme.radius
        antialiasing: theme.radius > 0
        color: control.highlighted ? theme.accent
                                   : (control.hovered || control.down || control.visualFocus) ? theme.colors.selection
                                                                                              : theme.background
    }
}
