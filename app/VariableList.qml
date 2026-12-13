import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ans, then the variables by name, with their values in the current base. Clicking one types its
// name at the cursor; × forgets a variable.
Rectangle {
    id: panel

    signal inserted(string text)

    radius: theme.radius
    color: theme.surface
    border.color: theme.border

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 4 * theme.textScale
        spacing: 4 * theme.textScale

        ListView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: calculator.variables
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            delegate: Rectangle {
                id: row

                required property var modelData

                width: ListView.view.width
                height: 36 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: rowHover.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
                                        : "transparent"

                HoverHandler {
                    id: rowHover

                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: panel.inserted(row.modelData.name)
                }
                ToolTip.visible: rowHover.hovered && !forgetHover.hovered
                ToolTip.text: "Type " + row.modelData.name
                ToolTip.delay: 600

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10 * theme.textScale
                    anchors.rightMargin: 6 * theme.textScale
                    spacing: 8 * theme.textScale

                    Text {
                        Layout.preferredWidth: Math.min(implicitWidth, row.width * 0.4)
                        text: row.modelData.name
                        elide: Text.ElideRight
                        font.family: "monospace"
                        font.pixelSize: 14 * theme.textScale
                        font.bold: row.modelData.ans
                        color: row.modelData.ans ? theme.accent : theme.foreground
                    }
                    Pill {
                        visible: row.modelData.real
                        text: "real"
                        tint: theme.blue
                    }
                    Text {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        horizontalAlignment: Text.AlignRight
                        text: row.modelData.value
                        elide: Text.ElideLeft
                        font.family: "monospace"
                        font.pixelSize: 14 * theme.textScale
                        color: theme.foreground
                    }
                    // ans can't be forgotten; its place keeps the values lined up.
                    Text {
                        Layout.preferredWidth: 20 * theme.textScale
                        horizontalAlignment: Text.AlignHCenter
                        text: row.modelData.ans ? "" : "×"
                        font.pixelSize: 16 * theme.textScale
                        color: forgetHover.hovered ? theme.red : theme.faint
                        opacity: rowHover.hovered ? 1 : 0

                        HoverHandler {
                            id: forgetHover

                            enabled: !row.modelData.ans
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            enabled: !row.modelData.ans
                            onTapped: calculator.ForgetVariable(row.modelData.name)
                        }
                        ToolTip.visible: forgetHover.hovered
                        ToolTip.text: "Forget " + row.modelData.name
                        ToolTip.delay: 300
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.bottomMargin: 4 * theme.textScale
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: list.count <= 1 ? "Assign one with name = expression, then Enter. ans is always the last result."
                                  : "click a name to type it  ·  × forgets it"
            font.pixelSize: (list.count <= 1 ? 13 : 11) * theme.textScale
            color: theme.faint
        }
    }
}
