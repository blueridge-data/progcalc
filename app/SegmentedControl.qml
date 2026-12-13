import QtQuick
import QtQuick.Controls

// A row of choices of which one is chosen, filled with the theme's mode color. Each option is
// { label, value, hint }; the hint, a shortcut, shows as a tooltip.
Row {
    id: control

    required property var options
    property var current

    signal chosen(var value)

    spacing: 2

    Repeater {
        model: control.options

        delegate: Rectangle {
            id: segment

            required property var modelData
            readonly property bool selected: control.current === modelData.value

            width: label.implicitWidth + 20 * theme.textScale
            height: 28 * theme.textScale
            radius: Math.min(4, theme.radius)
            color: selected ? theme.mode : hover.hovered ? theme.border : theme.surface

            Text {
                id: label

                anchors.centerIn: parent
                text: segment.modelData.label
                font.pixelSize: 12 * theme.textScale
                font.bold: segment.selected
                color: segment.selected ? theme.modeForeground : hover.hovered ? theme.foreground : theme.muted
            }

            HoverHandler {
                id: hover

                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                onTapped: control.chosen(segment.modelData.value)
            }

            ToolTip.visible: hover.hovered && (segment.modelData.hint ?? "") !== ""
            ToolTip.text: segment.modelData.hint ?? ""
            ToolTip.delay: 600
        }
    }
}
