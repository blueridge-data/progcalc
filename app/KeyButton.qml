import QtQuick
import QtQuick.Controls

// One key of the operations. Keys never take focus, so typing always goes to the entry.
Rectangle {
    id: key

    property string label
    // A second, smaller line: the C operator behind a named key ("AND" types "&").
    property string hint: ""
    // digit, operator, function, action or equals: how strongly the key is drawn.
    property string kind: "digit"
    property bool available: true
    // What the key does and how to type it, shown on hover.
    property string tip: ""

    signal activated

    radius: Math.min(6, theme.radius)
    opacity: available ? 1 : 0.3
    color: {
        const base = kind === "equals" ? theme.accent
                   : kind === "digit" ? Qt.lighter(theme.surface, theme.light ? 1.0 : 1.18)
                   : theme.surface;
        if (!available)
            return base;
        if (tap.pressed)
            return Qt.darker(base, 1.25);
        return hover.hovered ? Qt.lighter(base, theme.light ? 0.94 : 1.25) : base;
    }
    border.color: kind === "equals" ? "transparent" : theme.border
    border.width: theme.light ? 1 : 0

    Column {
        anchors.centerIn: parent

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: key.label
            // Named, as the numbers' is: an empty family is left to the system, which gives
            // monospace on Omarchy but a serif on a bare Ubuntu.
            font.family: "monospace"
            font.pixelSize: (key.kind === "digit" ? 18 : key.kind === "function" ? 14 : 15) * theme.textScale
            font.bold: key.kind === "equals"
            color: key.kind === "equals" ? theme.accentForeground
                 : key.kind === "operator" ? theme.operators
                 : key.kind === "function" || key.kind === "action" ? theme.foreground
                 : theme.foreground
        }
        // Only where there is room for it under the label.
        Text {
            visible: key.hint !== "" && key.height >= 32 * theme.textScale
            anchors.horizontalCenter: parent.horizontalCenter
            text: key.hint
            font.family: "monospace"
            font.pixelSize: 10 * theme.textScale
            color: theme.faint
        }
    }

    HoverHandler {
        id: hover

        enabled: key.available
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        id: tap

        enabled: key.available
        onTapped: key.activated()
    }
    ToolTip.visible: hover.hovered && tip !== ""
    ToolTip.text: tip
    ToolTip.delay: 500
}
