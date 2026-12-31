import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

Button {
    id: control
    Material.roundedScale: theme.radius
    Material.accent: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.background

    contentItem: Label {
        text: control.text
        font: control.font
        color: control.highlighted ? theme.accentForeground : theme.foreground
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
