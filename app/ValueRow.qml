import QtQuick
import QtQuick.Layouts

// One base's reading of the value, right-aligned like a calculator's display. Clicking the row
// makes it the input base; the active one is marked with the accent.
Rectangle {
    id: row

    required property string label
    required property string value
    property string note: ""
    property bool active: false
    // The value in the negative color.
    property bool negative: false
    // False for a row that is only a reading, not a base to switch to.
    property bool selectable: true

    signal selected
    signal copy

    implicitHeight: 26 * theme.textScale
    radius: Math.min(4, theme.radius)
    color: hover.hovered && selectable ? theme.surface : "transparent"

    Rectangle {
        visible: row.active
        width: 3
        height: parent.height - 8
        anchors.verticalCenter: parent.verticalCenter
        radius: 1.5
        color: theme.activeBase
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 12 * theme.textScale
        anchors.rightMargin: 12 * theme.textScale
        spacing: 10 * theme.textScale

        Text {
            Layout.preferredWidth: 36 * theme.textScale
            text: row.label
            font.pixelSize: 12 * theme.textScale
            font.bold: row.active
            font.letterSpacing: 1
            color: row.active ? theme.activeBase : theme.muted
        }
        CopyButton {
            // Shown only under the pointer, so the rows read as a display rather than a form.
            opacity: hover.hovered || copied ? 1 : 0
            onClicked: row.copy()
        }
        Text {
            visible: row.note !== ""
            text: row.note
            font.family: "monospace"
            font.pixelSize: 11 * theme.textScale
            color: theme.faint
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignRight
            elide: Text.ElideLeft
            text: row.value
            font.family: "monospace"
            font.pixelSize: 15 * theme.textScale
            color: row.negative ? theme.negative : row.active ? theme.foreground : theme.muted
        }
    }

    HoverHandler {
        id: hover

        cursorShape: row.selectable ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
    TapHandler {
        enabled: row.selectable
        onTapped: row.selected()
    }
}
