import QtQuick

// A short label in a tinted rounded box: a flag such as "overflow", or "→ name".
Rectangle {
    id: pill

    property alias text: label.text
    property color tint: theme.muted

    implicitWidth: label.implicitWidth + 14 * theme.textScale
    implicitHeight: label.implicitHeight + 6 * theme.textScale
    radius: Math.min(4, theme.radius)
    color: Qt.rgba(tint.r, tint.g, tint.b, 0.16)

    Text {
        id: label

        anchors.centerIn: parent
        font.pixelSize: 12 * theme.textScale
        color: pill.tint
    }
}
