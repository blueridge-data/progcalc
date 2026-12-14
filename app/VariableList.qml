import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// ans, then the variables by name, with their values in the current base, in a list that scrolls
// as the history's does. Clicking one types its name at the cursor; the × that hovering shows
// forgets a variable.
Rectangle {
    id: variables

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
            // Only when the list scrolls: even hidden, a scroll bar takes the presses along the right
            // edge, where each row's × is. The rows stay clear of it when it's there.
            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            }

            delegate: Rectangle {
                id: row

                required property var modelData

                objectName: "variable " + modelData.name
                width: ListView.view.width - (list.ScrollBar.vertical.visible ? list.ScrollBar.vertical.width : 0)
                height: 30 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: rowHover.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
                                        : "transparent"

                HoverHandler {
                    id: rowHover

                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: {
                        if (!forgetHover.hovered)
                            variables.inserted(row.modelData.name);
                    }
                }
                ToolTip.visible: rowHover.hovered && !forgetHover.hovered
                ToolTip.text: "Type " + row.modelData.name + "  ·  " + row.modelData.value
                              + (row.modelData.real ? "  ·  a real" : "")
                ToolTip.delay: 600

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 8 * theme.textScale
                    anchors.rightMargin: 4 * theme.textScale
                    spacing: 6 * theme.textScale

                    Text {
                        Layout.maximumWidth: row.width * 0.45
                        text: row.modelData.name
                        elide: Text.ElideRight
                        font.family: "monospace"
                        font.pixelSize: 13 * theme.textScale
                        font.bold: row.modelData.ans
                        color: row.modelData.ans ? theme.accent : theme.variables
                    }
                    // A long value is cut at the left, where its least telling digits are.
                    Text {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        horizontalAlignment: Text.AlignRight
                        text: row.modelData.value
                        elide: Text.ElideLeft
                        font.family: "monospace"
                        font.pixelSize: 13 * theme.textScale
                        color: row.modelData.real ? theme.blue : theme.muted
                    }
                    // ans can't be forgotten; its place keeps the values lined up.
                    Text {
                        objectName: "forget " + row.modelData.name
                        Layout.preferredWidth: 14 * theme.textScale
                        horizontalAlignment: Text.AlignHCenter
                        text: row.modelData.ans ? "" : "×"
                        font.pixelSize: 14 * theme.textScale
                        color: forgetHover.hovered ? theme.red : theme.faint
                        opacity: rowHover.hovered ? 1 : 0

                        HoverHandler {
                            id: forgetHover

                            enabled: !row.modelData.ans
                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            enabled: !row.modelData.ans
                            onTapped: {
                                // Forgetting it makes the rows anew, this one too: after this.
                                const name = row.modelData.name;
                                Qt.callLater(() => calculator.ForgetVariable(name));
                            }
                        }
                        ToolTip.visible: forgetHover.hovered
                        ToolTip.text: row.modelData.pin ? "Unpin" : "Forget " + row.modelData.name
                        ToolTip.delay: 300
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.margins: 4 * theme.textScale
            visible: list.count <= 1
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: "name = expression keeps a value here"
            font.pixelSize: 11 * theme.textScale
            color: theme.faint
        }
    }
}
