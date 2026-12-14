import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The committed expressions, newest first, each with its result, both in the current base.
// Clicking an expression puts it back in the entry; clicking a result types its value at the cursor.
Rectangle {
    id: panel

    signal recalled(int index)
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
            model: calculator.history
            boundsBehavior: Flickable.StopAtBounds
            // Only when the list scrolls: even hidden, a scroll bar takes the presses along the right
            // edge, where each row's × is. The rows stay clear of it when it's there.
            ScrollBar.vertical: ScrollBar {
                policy: list.contentHeight > list.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            }

            // In the middle of the empty list, on every Qt: in the footer, Qt 6.2 left it at the
            // bottom.
            Text {
                anchors.centerIn: parent
                width: parent.width - 24 * theme.textScale
                visible: list.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: "Nothing yet. Press Enter and the expression and its result are kept here, between runs too."
                font.pixelSize: 13 * theme.textScale
                color: theme.faint
            }

            delegate: Rectangle {
                id: row

                required property var modelData

                objectName: "history " + modelData.index
                width: ListView.view.width - (list.ScrollBar.vertical.visible ? list.ScrollBar.vertical.width : 0)
                height: 36 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: rowHover.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
                                        : "transparent"

                HoverHandler {
                    id: rowHover
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10 * theme.textScale
                    anchors.rightMargin: 10 * theme.textScale
                    spacing: 8 * theme.textScale

                    Text {
                        // A nominal preferred width: the expression takes what the result leaves.
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        text: row.modelData.expression
                        elide: Text.ElideRight
                        font.family: "monospace"
                        font.pixelSize: 14 * theme.textScale
                        color: expressionHover.hovered ? theme.foreground : theme.muted

                        HoverHandler {
                            id: expressionHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: panel.recalled(row.modelData.index)
                        }
                        ToolTip.visible: expressionHover.hovered
                        ToolTip.text: "Put it back in the entry"
                        ToolTip.delay: 600
                    }
                    Text {
                        text: "="
                        font.pixelSize: 13 * theme.textScale
                        color: theme.faint
                    }
                    Text {
                        Layout.maximumWidth: row.width * 0.55
                        text: row.modelData.result
                        elide: Text.ElideLeft
                        font.family: "monospace"
                        font.pixelSize: 14 * theme.textScale
                        font.underline: resultHover.hovered
                        color: resultHover.hovered ? theme.accent : theme.foreground

                        HoverHandler {
                            id: resultHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: panel.inserted(row.modelData.entry)
                        }
                        ToolTip.visible: resultHover.hovered
                        ToolTip.text: "Type this value"
                        ToolTip.delay: 600
                    }
                    // Pins this entry's value to compare the result against.
                    Text {
                        objectName: "pin " + row.modelData.index
                        text: "pin"
                        font.pixelSize: 11 * theme.textScale
                        color: pinHover.hovered ? theme.accent : theme.faint
                        opacity: rowHover.hovered ? 1 : 0

                        HoverHandler {
                            id: pinHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: {
                                // Pinning makes the rows anew, this one too: after this handler.
                                const index = row.modelData.index;
                                Qt.callLater(() => calculator.PinHistoryEntry(index));
                            }
                        }
                        ToolTip.visible: pinHover.hovered
                        ToolTip.text: "Compare the result against this"
                        ToolTip.delay: 300
                    }
                    // Shown under the pointer, as a variable's is.
                    Text {
                        objectName: "forget " + row.modelData.index
                        Layout.preferredWidth: 16 * theme.textScale
                        horizontalAlignment: Text.AlignHCenter
                        text: "×"
                        font.pixelSize: 16 * theme.textScale
                        color: forgetHover.hovered ? theme.red : theme.faint
                        opacity: rowHover.hovered ? 1 : 0

                        HoverHandler {
                            id: forgetHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: calculator.ForgetHistoryEntry(row.modelData.index)
                        }
                        ToolTip.visible: forgetHover.hovered
                        ToolTip.text: "Remove from the history"
                        ToolTip.delay: 300
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.bottomMargin: 4 * theme.textScale
            Layout.leftMargin: 6 * theme.textScale
            Layout.rightMargin: 6 * theme.textScale
            spacing: 8 * theme.textScale

            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                elide: Text.ElideRight
                text: list.count === 0 ? "" : "click to reuse  ·  click a result to type it"
                font.pixelSize: 11 * theme.textScale
                color: theme.faint
            }

            // Clearing can't be undone and the history is kept between runs, so the first click
            // only asks; a second within a few seconds clears it.
            Rectangle {
                id: clearButton

                objectName: "clearHistory"
                property bool confirming: false

                visible: list.count > 0
                implicitWidth: clearText.implicitWidth + 16 * theme.textScale
                implicitHeight: clearText.implicitHeight + 8 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: confirming ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.18)
                     : clearHover.hovered ? theme.border : "transparent"

                Text {
                    id: clearText

                    anchors.centerIn: parent
                    text: clearButton.confirming ? "Clear all " + list.count + "?" : "Clear history"
                    font.pixelSize: 12 * theme.textScale
                    color: clearButton.confirming ? theme.red : clearHover.hovered ? theme.foreground : theme.muted
                }
                HoverHandler {
                    id: clearHover

                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: {
                        if (clearButton.confirming) {
                            clearButton.confirming = false;
                            calculator.ClearHistory();
                        } else {
                            clearButton.confirming = true;
                            confirmWindow.restart();
                        }
                    }
                }
                Timer {
                    id: confirmWindow

                    interval: 3000
                    onTriggered: clearButton.confirming = false
                }
            }
        }
    }
}
