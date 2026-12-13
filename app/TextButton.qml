import QtQuick
import QtQuick.Controls

// A quiet button of text; strong for the main action, danger while it asks to be sure.
Rectangle {
    id: button

    property string label
    property string hint
    property bool danger: false
    property bool strong: false
    signal activated

    implicitWidth: buttonText.implicitWidth + 16 * theme.textScale
    implicitHeight: buttonText.implicitHeight + 8 * theme.textScale
    radius: Math.min(4, theme.radius)
    opacity: enabled ? 1 : 0.4
    color: strong ? (buttonHover.hovered ? Qt.lighter(theme.accent, 1.1) : theme.accent)
         : danger ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.18)
         : buttonHover.hovered ? theme.border : "transparent"

    Text {
        id: buttonText

        anchors.centerIn: parent
        text: button.label
        font.pixelSize: 12 * theme.textScale
        font.bold: button.strong
        color: button.strong ? theme.accentForeground : button.danger ? theme.red
             : buttonHover.hovered ? theme.foreground : theme.muted
    }
    HoverHandler {
        id: buttonHover

        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        onTapped: button.activated()
    }
    ToolTip.visible: buttonHover.hovered && hint !== ""
    ToolTip.text: hint
    ToolTip.delay: 600
}
