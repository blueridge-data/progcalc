import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Every shortcut, and what clicking and the entry do, shown on F1.
Popup {
    id: overlay

    readonly property var shortcuts: [
        ["Enter  or  =", "Commit the result as ans"],
        ["Esc", "Clear the entry; on an empty entry, reset ans to 0"],
        ["↑  /  ↓", "Earlier / later expressions, kept between runs"],
        ["Tab  /  Shift+Tab", "Next / previous input base"],
        ["Alt+H  D  O  B", "Input in HEX, DEC, OCT or BIN"],
        ["Alt+W", "Next word size; in float mode, float or double"],
        ["Alt+S", "Signed / unsigned"],
        ["Alt+R", "Integer / floating point"],
        ["Ctrl+C", "Copy the result, when nothing is selected"],
        ["Ctrl+P", "Pin the result to compare against, or unpin it; pin names it"],
        ["Alt+T", "Next color theme; Alt+Shift+T, the one before"],
        ["F1  or  Ctrl+?", "Show these shortcuts"],
        ["Ctrl+Q", "Quit"]
    ]

    anchors.centerIn: Overlay.overlay
    width: Math.min(implicitWidth, Overlay.overlay.width - 24)
    modal: true
    padding: 22 * theme.textScale

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        radius: theme.radius
    }

    ColumnLayout {
        width: parent.width
        spacing: 10 * theme.textScale

        Text {
            text: "Shortcuts"
            font.pixelSize: 16 * theme.textScale
            font.bold: true
            color: theme.foreground
        }
        Repeater {
            model: overlay.shortcuts

            delegate: RowLayout {
                required property var modelData

                Layout.fillWidth: true
                spacing: 16 * theme.textScale

                Text {
                    Layout.preferredWidth: 130 * theme.textScale
                    Layout.alignment: Qt.AlignTop
                    text: modelData[0]
                    font.family: "monospace"
                    font.pixelSize: 13 * theme.textScale
                    color: theme.accent
                }
                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: modelData[1]
                    font.pixelSize: 13 * theme.textScale
                    color: theme.foreground
                }
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.topMargin: 4 * theme.textScale
            wrapMode: Text.WordWrap
            text: "Click a base to type in it, and a bit to flip it. An operator on an empty entry continues from the last result. \"name = …\" assigns a variable; ans is the last result."
            font.pixelSize: 12 * theme.textScale
            color: theme.muted
        }
    }
}
