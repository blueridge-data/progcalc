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
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.bottomMargin: 4 * theme.textScale
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: list.count === 0 ? "Nothing yet. Press Enter or = and the expression and its result are kept here, between runs too."
                                   : "click an expression to reuse it  ·  click a result to type it  ·  ↑ ↓ in the entry"
            font.pixelSize: (list.count === 0 ? 13 : 11) * theme.textScale
            color: theme.faint
        }
    }
}
