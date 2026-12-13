import QtQuick
import QtQuick.Layouts

// While a value is pinned: the pinned value, and how the result differs from it, in the same
// colours as the bit pad uses: green for bits turned on, red for bits turned off.
Rectangle {
    id: bar

    readonly property var compare: calculator.compare
    readonly property bool same: (compare.count ?? 0) === 0

    // Done here; the entry can have the keyboard back.
    signal finished

    implicitHeight: rows.implicitHeight + 16 * theme.textScale
    radius: theme.radius
    color: theme.surface
    border.color: theme.border

    // A label and its value; empty values are left out.
    component Datum: Row {
        property string label
        property string value
        property color tint: theme.foreground

        visible: value !== ""
        spacing: 5 * theme.textScale

        Text {
            anchors.baseline: valueText.baseline
            text: parent.label
            font.pixelSize: 10 * theme.textScale
            font.bold: true
            font.capitalization: Font.AllUppercase
            color: theme.faint
        }
        Text {
            id: valueText

            text: parent.value
            font.family: "monospace"
            font.pixelSize: 13 * theme.textScale
            color: parent.tint
        }
    }

    ColumnLayout {
        id: rows

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 12 * theme.textScale
        anchors.rightMargin: 6 * theme.textScale
        spacing: 4 * theme.textScale

        RowLayout {
            Layout.fillWidth: true
            spacing: 12 * theme.textScale

            Datum {
                label: "pinned"
                value: bar.compare.pin ?? ""
            }
            // The history expression it came from.
            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                text: (bar.compare.label ?? "") === "" ? "" : "from  " + bar.compare.label
                elide: Text.ElideRight
                font.family: "monospace"
                font.pixelSize: 12 * theme.textScale
                color: theme.faint
            }
            TextButton {
                objectName: "unpin"
                label: "Unpin"
                hint: "Ctrl+P"
                onActivated: {
                    calculator.Unpin();
                    bar.finished();
                }
            }
        }
        Flow {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 16 * theme.textScale

            Text {
                visible: bar.same
                text: "the same as the pinned value"
                font.pixelSize: 12 * theme.textScale
                color: theme.green
            }
            Datum {
                visible: !bar.same
                label: "xor"
                value: bar.compare.xor ?? ""
            }
            Datum {
                visible: !bar.same
                label: (bar.compare.count ?? 0) === 1 ? "1 bit differs" : (bar.compare.count ?? 0) + " bits differ"
                value: bar.compare.differ ?? ""
                tint: theme.muted
            }
            Datum {
                visible: !bar.same && (bar.compare.on ?? "") !== ""
                label: "on"
                value: bar.compare.on ?? ""
                tint: theme.green
            }
            Datum {
                visible: !bar.same && (bar.compare.off ?? "") !== ""
                label: "off"
                value: bar.compare.off ?? ""
                tint: theme.red
            }
        }
    }
}
