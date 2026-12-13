import QtQuick

// A line of text to type in. Material's TextField floats its placeholder above the text once it
// has focus, over whatever label is above it.
Rectangle {
    id: box

    property alias text: input.text
    property alias input: input
    property string placeholder
    property bool monospace: false
    property bool bad: false
    // Wraps onto more lines as the text grows, rather than scrolling sideways; Enter still
    // accepts, so the text stays one line of its own.
    property bool wrap: false
    signal accepted
    signal escaped

    function selectAll() {
        input.selectAll();
    }

    implicitHeight: input.implicitHeight + 14 * theme.textScale
    radius: Math.min(4, theme.radius)
    color: theme.background
    border.color: bad ? theme.red : input.activeFocus ? theme.accent : theme.border
    // Focus given to the box goes to its text.
    onActiveFocusChanged: {
        if (activeFocus)
            input.forceActiveFocus();
    }

    TextInput {
        id: input

        anchors.fill: parent
        anchors.leftMargin: 8 * theme.textScale
        anchors.rightMargin: 8 * theme.textScale
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        wrapMode: box.wrap ? TextInput.WrapAtWordBoundaryOrAnywhere : TextInput.NoWrap
        selectByMouse: true
        font.family: box.monospace ? "monospace" : Qt.application.font.family
        font.pixelSize: 14 * theme.textScale
        color: theme.foreground
        selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.4)
        selectedTextColor: theme.foreground
        onAccepted: box.accepted()
        Keys.onEscapePressed: box.escaped()
    }
    Text {
        anchors.fill: input
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: input.horizontalAlignment
        visible: input.text === ""
        text: box.placeholder
        font: input.font
        color: theme.faint
    }
}
