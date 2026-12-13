import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The fields of the shown layout, each with its bits and value, and the layouts to pick from.
// A one-bit field flips with a click; a wider one takes a typed value. Hovering a field marks its
// bits on the bit pad, and clicking its name selects them there. The user's own layouts are
// written and changed here too, checked as they are typed.
Rectangle {
    id: panel

    // The bit pad's field tints, so the swatches match it.
    property var tints: []
    // The layout being written, and the name it had (empty for a new one).
    property bool writing: false
    property string original: ""
    readonly property bool real: calculator.real
    readonly property var current: {
        for (const layout of calculator.layouts) {
            if (layout.name === calculator.layout)
                return layout;
        }
        return null;
    }

    // A field's bits to mark on the bit pad, or -1 and -1 for none.
    signal highlighted(int high, int low)
    signal selected(int high, int low)
    // Done with the keyboard here; the entry can have it back.
    signal finished

    function write(name, spec, original) {
        nameField.text = name;
        specField.text = spec;
        panel.original = original;
        panel.writing = true;
        (name === "" ? nameField : specField).forceActiveFocus();
    }

    function stopWriting() {
        writing = false;
        deleteButton.confirming = false;
        finished();
    }

    radius: theme.radius
    color: theme.surface
    border.color: theme.border
    onWritingChanged: highlighted(-1, -1)

    // A quiet button of text, as the history's Clear is.
    component TextButton: Rectangle {
        id: button

        property string label
        property string hint
        property bool danger: false
        property bool strong: false
        signal activated

        implicitWidth: buttonText.implicitWidth + 16 * theme.textScale
        implicitHeight: buttonText.implicitHeight + 8 * theme.textScale
        radius: Math.min(4, theme.radius)
        opacity: enabled ? 1 : 0.4
        color: strong ? (buttonHover.hovered ? Qt.lighter(theme.accent, 1.1) : theme.accent)
             : danger ? Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.18)
             : buttonHover.hovered ? theme.border : "transparent"

        Text {
            id: buttonText

            anchors.centerIn: parent
            text: button.label
            font.pixelSize: 12 * theme.textScale
            font.bold: button.strong
            color: button.strong ? theme.accentForeground : button.danger ? theme.red
                 : buttonHover.hovered ? theme.foreground : theme.muted
        }
        HoverHandler {
            id: buttonHover

            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            onTapped: button.activated()
        }
        ToolTip.visible: buttonHover.hovered && hint !== ""
        ToolTip.text: hint
        ToolTip.delay: 600
    }

    // A line of text to type in. Material's TextField floats its placeholder above the text once
    // it has focus, over the label above it here.
    component InputBox: Rectangle {
        id: box

        property alias text: input.text
        property alias input: input
        property string placeholder
        property bool monospace: false
        property bool bad: false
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

    // One line of the layout picker.
    component PickerRow: Rectangle {
        id: pickerRow

        property string label
        property bool current: false
        property bool quiet: false
        signal picked

        width: picker.contentWidth
        height: 28 * theme.textScale
        radius: Math.min(4, theme.radius)
        color: pickerHover.hovered ? theme.border : "transparent"

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 8 * theme.textScale
            anchors.verticalCenter: parent.verticalCenter
            text: (pickerRow.current ? "✓  " : "    ") + pickerRow.label
            font.pixelSize: 13 * theme.textScale
            font.bold: pickerRow.current
            color: pickerRow.quiet ? theme.muted : theme.foreground
        }
        HoverHandler {
            id: pickerHover

            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            onTapped: {
                picker.close();
                pickerRow.picked();
            }
        }
    }

    component Separator: Rectangle {
        width: picker.contentWidth
        height: 1
        color: theme.border
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6 * theme.textScale
        spacing: 4 * theme.textScale

        // Which layout, and what to do with it.
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 4 * theme.textScale
            spacing: 6 * theme.textScale

            Rectangle {
                id: pickerButton

                objectName: "layoutPicker"
                visible: !panel.writing
                enabled: !panel.real
                Layout.preferredWidth: Math.max(150 * theme.textScale, pickerText.implicitWidth + 36 * theme.textScale)
                implicitHeight: 28 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: pickerButtonHover.hovered && enabled ? theme.border : "transparent"
                border.color: theme.border

                Text {
                    id: pickerText

                    anchors.left: parent.left
                    anchors.leftMargin: 10 * theme.textScale
                    anchors.verticalCenter: parent.verticalCenter
                    text: calculator.layout === "" ? "No layout" : calculator.layout
                    font.pixelSize: 13 * theme.textScale
                    font.bold: calculator.layout !== ""
                    color: calculator.layout === "" ? theme.muted : theme.foreground
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: 8 * theme.textScale
                    anchors.verticalCenter: parent.verticalCenter
                    visible: pickerButton.enabled
                    text: "▾"
                    font.pixelSize: 12 * theme.textScale
                    color: theme.muted
                }
                HoverHandler {
                    id: pickerButtonHover

                    cursorShape: pickerButton.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                }
                TapHandler {
                    onTapped: picker.open()
                }

                Popup {
                    id: picker

                    y: pickerButton.height + 4 * theme.textScale
                    width: 220 * theme.textScale
                    padding: 4 * theme.textScale
                    background: Rectangle {
                        radius: theme.radius
                        color: theme.surface
                        border.color: theme.border
                    }
                    contentItem: Column {
                        spacing: 2

                        PickerRow {
                            label: "No layout"
                            quiet: true
                            current: calculator.layout === ""
                            onPicked: calculator.layout = ""
                        }
                        Separator {}
                        Repeater {
                            model: calculator.layouts

                            delegate: PickerRow {
                                required property var modelData

                                label: modelData.name
                                current: calculator.layout === modelData.name
                                onPicked: calculator.layout = modelData.name
                            }
                        }
                        Separator {}
                        PickerRow {
                            label: "New layout…"
                            quiet: true
                            onPicked: panel.write("", "", "")
                        }
                    }
                }
            }
            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: pickerButton.implicitHeight
                visible: panel.writing
                verticalAlignment: Text.AlignVCenter
                text: panel.original === "" ? "New layout" : "Changing " + panel.original
                elide: Text.ElideRight
                font.pixelSize: 13 * theme.textScale
                font.bold: true
                color: theme.foreground
            }
            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                visible: panel.real
                text: "real mode shows the double"
                elide: Text.ElideRight
                font.pixelSize: 11 * theme.textScale
                color: theme.faint
            }
            Item {
                Layout.fillWidth: true
                visible: !panel.real && !panel.writing
            }
            TextButton {
                visible: !panel.real && !panel.writing && panel.current !== null
                label: panel.current !== null && panel.current.builtIn ? "Copy" : "Edit"
                hint: panel.current !== null && panel.current.builtIn ? "Make a layout of your own from this one"
                                                                      : "Change this layout"
                onActivated: {
                    if (panel.current.builtIn)
                        panel.write(panel.current.name + " copy", panel.current.spec, "");
                    else
                        panel.write(panel.current.name, panel.current.spec, panel.current.name);
                }
            }
            TextButton {
                visible: !panel.real && !panel.writing
                label: "New"
                hint: "Write a layout of your own"
                onActivated: panel.write("", "", "")
            }
        }

        // The fields.
        ListView {
            id: list

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !panel.writing && count > 0
            clip: true
            model: calculator.fields
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            // The row whose value is being typed, if any.
            property int editing: -1
            property string error: ""

            onCountChanged: editing = -1

            delegate: Rectangle {
                id: row

                required property var modelData
                required property int index
                readonly property bool flag: modelData.width === 1
                readonly property bool editing: list.editing === index

                width: ListView.view.width
                height: (editing && list.error !== "" ? 50 : 32) * theme.textScale
                radius: Math.min(4, theme.radius)
                color: rowHover.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
                                        : "transparent"

                HoverHandler {
                    id: rowHover

                    onHoveredChanged: {
                        if (hovered)
                            panel.highlighted(row.modelData.high, row.modelData.low);
                        else
                            panel.highlighted(-1, -1);
                    }
                }

                RowLayout {
                    id: rowContent

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 32 * theme.textScale
                    anchors.leftMargin: 8 * theme.textScale
                    anchors.rightMargin: 6 * theme.textScale
                    spacing: 8 * theme.textScale

                    Rectangle {
                        implicitWidth: 10 * theme.textScale
                        implicitHeight: 10 * theme.textScale
                        radius: 2
                        color: panel.tints[row.modelData.color % 4] ?? theme.accent
                    }
                    // The name and bits select the field on the bit pad.
                    Row {
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        spacing: 8 * theme.textScale

                        Text {
                            id: nameText

                            text: row.modelData.name
                            font.family: "monospace"
                            font.pixelSize: 14 * theme.textScale
                            font.bold: true
                            color: theme.foreground
                        }
                        Text {
                            anchors.baseline: nameText.baseline
                            text: (row.flag ? "[" + row.modelData.low + "]"
                                            : "[" + row.modelData.high + ":" + row.modelData.low + "]")
                                  + (row.modelData.clipped ? "…" : "")
                            font.family: "monospace"
                            font.pixelSize: 11 * theme.textScale
                            color: theme.faint
                        }

                        HoverHandler {
                            id: nameHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: panel.selected(row.modelData.high, row.modelData.low)
                        }
                        ToolTip.visible: nameHover.hovered
                        ToolTip.text: row.modelData.clipped ? "Select its bits; the rest are above the word"
                                                            : "Select its bits on the bit pad"
                        ToolTip.delay: 600
                    }

                    // A flag: 0 or 1, flipped with a click.
                    Rectangle {
                        objectName: "flag " + row.modelData.name
                        visible: row.flag
                        implicitWidth: 30 * theme.textScale
                        implicitHeight: 22 * theme.textScale
                        radius: Math.min(4, theme.radius)
                        color: row.modelData.dec === "1" ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.3)
                             : flagHover.hovered ? theme.border : "transparent"
                        border.color: theme.border

                        Text {
                            anchors.centerIn: parent
                            text: row.modelData.dec
                            font.family: "monospace"
                            font.pixelSize: 14 * theme.textScale
                            font.bold: row.modelData.dec === "1"
                            color: row.modelData.dec === "1" ? theme.foreground : theme.muted
                        }
                        HoverHandler {
                            id: flagHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: calculator.FlipBit(row.modelData.low)
                        }
                        ToolTip.visible: flagHover.hovered
                        ToolTip.text: "Flip " + row.modelData.name
                        ToolTip.delay: 600
                    }

                    // A wider field: its value, in the current base and in decimal, which takes a
                    // new one when clicked.
                    Text {
                        visible: !row.flag && !row.editing && calculator.radix !== 10
                        text: row.modelData.dec
                        font.family: "monospace"
                        font.pixelSize: 12 * theme.textScale
                        color: theme.faint
                    }
                    Rectangle {
                        objectName: "value " + row.modelData.name
                        visible: !row.flag && !row.editing
                        implicitWidth: valueText.implicitWidth + 12 * theme.textScale
                        implicitHeight: 24 * theme.textScale
                        radius: Math.min(4, theme.radius)
                        color: valueHover.hovered ? theme.border : "transparent"

                        Text {
                            id: valueText

                            anchors.centerIn: parent
                            text: row.modelData.value
                            font.family: "monospace"
                            font.pixelSize: 14 * theme.textScale
                            color: theme.foreground
                        }
                        HoverHandler {
                            id: valueHover

                            cursorShape: Qt.IBeamCursor
                        }
                        TapHandler {
                            onTapped: {
                                list.error = "";
                                list.editing = row.index;
                            }
                        }
                        ToolTip.visible: valueHover.hovered
                        ToolTip.text: "Type a new value for " + row.modelData.name
                        ToolTip.delay: 600
                    }
                    InputBox {
                        id: valueField

                        visible: row.editing
                        Layout.preferredWidth: 150 * theme.textScale
                        implicitHeight: 26 * theme.textScale
                        monospace: true
                        bad: list.error !== ""
                        input.horizontalAlignment: TextInput.AlignRight
                        onVisibleChanged: {
                            // Focus first: Qt 6.4 drops a selection made before it.
                            if (visible) {
                                forceActiveFocus();
                                text = row.modelData.value;
                                selectAll();
                            }
                        }
                        input.onTextEdited: list.error = ""
                        onAccepted: {
                            // Setting the field remakes every row, this one too, and its ids go
                            // with it: what is needed after is kept first.
                            const view = list;
                            const owner = panel;
                            const error = calculator.SetField(row.modelData.high, row.modelData.low, text);
                            view.error = error;
                            if (error === "") {
                                view.editing = -1;
                                owner.finished();
                            }
                        }
                        onEscaped: {
                            list.editing = -1;
                            panel.finished();
                        }
                    }
                }
                Text {
                    anchors.top: rowContent.bottom
                    anchors.right: parent.right
                    anchors.rightMargin: 8 * theme.textScale
                    anchors.left: parent.left
                    anchors.leftMargin: 8 * theme.textScale
                    visible: row.editing && list.error !== ""
                    horizontalAlignment: Text.AlignRight
                    elide: Text.ElideRight
                    text: list.error
                    font.pixelSize: 11 * theme.textScale
                    color: theme.red
                }
            }
        }

        // No layout yet.
        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 1
            Layout.margins: 12 * theme.textScale
            visible: !panel.writing && list.count === 0
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            lineHeight: 1.2
            text: calculator.layout === ""
                  ? "A layout names the fields of a register or a format, such as x86 EFLAGS or an IEEE float, so you can read and set each one.\n\nPick one above, or write your own with New."
                  : "None of " + calculator.layout + "'s fields are in the " + calculator.bits + "-bit word."
            font.pixelSize: 13 * theme.textScale
            color: theme.faint
        }

        // Writing a layout.
        ColumnLayout {
            id: writer

            readonly property var check: calculator.CheckLayout(nameField.text, specField.text, panel.original)
            readonly property bool ready: check.nameError === "" && check.specError === ""

            function save() {
                if (calculator.SaveLayout(nameField.text, specField.text, panel.original) === "")
                    panel.stopWriting();
            }

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 4 * theme.textScale
            Layout.rightMargin: 4 * theme.textScale
            visible: panel.writing
            spacing: 4 * theme.textScale

            Text {
                text: "Name"
                font.pixelSize: 11 * theme.textScale
                color: theme.faint
            }
            InputBox {
                id: nameField

                objectName: "layoutName"
                Layout.fillWidth: true
                placeholder: "e.g. UART control"
                onAccepted: specField.forceActiveFocus()
                onEscaped: panel.stopWriting()
            }
            Text {
                // Only once there is something to say it about.
                visible: nameField.text !== "" && writer.check.nameError !== ""
                text: writer.check.nameError
                font.pixelSize: 11 * theme.textScale
                color: theme.red
            }
            Text {
                Layout.topMargin: 4 * theme.textScale
                text: "Fields  ·  NAME[bit] or NAME[hi:lo], separated by spaces"
                font.pixelSize: 11 * theme.textScale
                color: theme.faint
            }
            InputBox {
                id: specField

                objectName: "layoutSpec"
                Layout.fillWidth: true
                placeholder: "EN[0] MODE[3:1] DIV[15:8]"
                monospace: true
                bad: text.trim() !== "" && writer.check.specError !== ""
                onAccepted: writer.save()
                onEscaped: panel.stopWriting()
            }
            // What it reads as, or why it doesn't.
            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                visible: specField.text.trim() !== "" && writer.check.specError !== ""
                wrapMode: Text.WordWrap
                text: writer.check.specError
                font.pixelSize: 11 * theme.textScale
                color: theme.red
            }
            Flow {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.topMargin: 2 * theme.textScale
                visible: writer.check.specError === ""
                spacing: 6 * theme.textScale

                Repeater {
                    model: writer.check.fields

                    delegate: Rectangle {
                        required property var modelData

                        width: chipText.implicitWidth + 12 * theme.textScale
                        height: chipText.implicitHeight + 6 * theme.textScale
                        radius: Math.min(4, theme.radius)
                        color: {
                            const tint = panel.tints[modelData.color % 4] ?? theme.accent;
                            return Qt.rgba(tint.r, tint.g, tint.b, 0.2);
                        }

                        Text {
                            id: chipText

                            anchors.centerIn: parent
                            text: modelData.name + " " + (modelData.high === modelData.low ? modelData.low
                                                          : modelData.high + ":" + modelData.low)
                            font.family: "monospace"
                            font.pixelSize: 11 * theme.textScale
                            color: theme.foreground
                        }
                    }
                }
            }
            Item {
                Layout.fillHeight: true
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 6 * theme.textScale

                // Deleting can't be undone, so the first click only asks.
                TextButton {
                    id: deleteButton

                    property bool confirming: false

                    visible: panel.original !== ""
                    label: confirming ? "Delete " + panel.original + "?" : "Delete"
                    danger: confirming
                    onActivated: {
                        if (confirming) {
                            calculator.DeleteLayout(panel.original);
                            panel.stopWriting();
                        } else {
                            confirming = true;
                            confirmWindow.restart();
                        }
                    }

                    Timer {
                        id: confirmWindow

                        interval: 3000
                        onTriggered: deleteButton.confirming = false
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                TextButton {
                    label: "Cancel"
                    hint: "Esc"
                    onActivated: panel.stopWriting()
                }
                TextButton {
                    objectName: "saveLayout"
                    label: "Save"
                    hint: "Enter"
                    strong: true
                    enabled: writer.ready
                    onActivated: writer.save()
                }
            }
        }
    }
}
