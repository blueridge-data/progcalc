import QtQuick

// A small "Copy" button that says "Copied" for a moment after it is pressed.
Rectangle {
    id: button

    property bool copied: false

    signal clicked

    function trigger() {
        clicked();
        copied = true;
        reset.restart();
    }

    implicitWidth: label.implicitWidth + 16 * theme.textScale
    implicitHeight: label.implicitHeight + 8 * theme.textScale
    radius: Math.min(4, theme.radius)
    color: hover.hovered ? theme.border : "transparent"

    Text {
        id: label

        anchors.centerIn: parent
        text: button.copied ? "Copied" : "Copy"
        font.pixelSize: 11 * theme.textScale
        color: button.copied ? theme.green : hover.hovered ? theme.foreground : theme.muted
    }

    HoverHandler {
        id: hover

        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        onTapped: button.trigger()
    }
    Timer {
        id: reset

        interval: 1200
        onTriggered: button.copied = false
    }
}
