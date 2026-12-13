import QtQuick
import QtQuick.Controls

// ans, then the variables by name, as one line of chips with their values in the current base.
// Clicking one types its name at the cursor; the × that hovering shows forgets a variable.
Item {
    id: variableChips

    signal inserted(string text)

    implicitHeight: flow.implicitHeight

    Flow {
        id: flow

        width: parent.width
        spacing: 5 * theme.textScale

        Repeater {
            model: calculator.variables

            delegate: Rectangle {
                id: chip

                required property var modelData

                objectName: "variable " + modelData.name
                width: chipRow.implicitWidth + 14 * theme.textScale
                height: 24 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: chipHover.hovered ? theme.border : "transparent"
                border.color: theme.border

                HoverHandler {
                    id: chipHover

                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: {
                        if (!forgetHover.hovered)
                            variableChips.inserted(chip.modelData.name);
                    }
                }
                ToolTip.visible: chipHover.hovered && !forgetHover.hovered
                ToolTip.text: "Type " + chip.modelData.name + (chip.modelData.real ? "  ·  a real" : "")
                ToolTip.delay: 600

                Row {
                    id: chipRow

                    anchors.centerIn: parent
                    spacing: 6 * theme.textScale

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: chip.modelData.name
                        font.family: "monospace"
                        font.pixelSize: 12 * theme.textScale
                        font.bold: chip.modelData.ans
                        color: chip.modelData.ans ? theme.accent : theme.foreground
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        // A long value is cut at the left, where its least telling digits are.
                        width: Math.min(implicitWidth, 160 * theme.textScale)
                        text: chip.modelData.value
                        elide: Text.ElideLeft
                        font.family: "monospace"
                        font.pixelSize: 12 * theme.textScale
                        color: chip.modelData.real ? theme.blue : theme.muted
                    }
                    // ans can't be forgotten. The × keeps its place, so hovering moves nothing.
                    Text {
                        visible: !chip.modelData.ans
                        anchors.verticalCenter: parent.verticalCenter
                        text: "×"
                        font.pixelSize: 13 * theme.textScale
                        color: forgetHover.hovered ? theme.red : theme.faint
                        opacity: chipHover.hovered ? 1 : 0

                        HoverHandler {
                            id: forgetHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: {
                                // Forgetting it makes the chips anew, this one too: after this.
                                const name = chip.modelData.name;
                                Qt.callLater(() => calculator.ForgetVariable(name));
                            }
                        }
                        ToolTip.visible: forgetHover.hovered
                        ToolTip.text: "Forget " + chip.modelData.name
                        ToolTip.delay: 300
                    }
                }
            }
        }
        Text {
            height: 24 * theme.textScale
            visible: calculator.variables.length <= 1
            verticalAlignment: Text.AlignVCenter
            leftPadding: 4 * theme.textScale
            text: "name = expression keeps a value"
            font.pixelSize: 11 * theme.textScale
            color: theme.faint
        }
    }
}
