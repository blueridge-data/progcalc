import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Under the bit pad: the layout picker, then the shown layout's fields as chips, highest first and
// tinted as the bit pad tints them. A one-bit field lights up when set and flips with a click; a
// wider one shows its value and takes a typed one. Hovering a chip marks its bits on the pad.
// Layouts of one's own are written in an overlay, from the picker.
Item {
    id: fieldChips

    // The bit pad's field tints.
    property var tints: []

    // A field's bits to mark on the bit pad, or -1 and -1 for none.
    signal highlighted(int high, int low)
    // Done with the keyboard here; the entry can have it back.
    signal finished

    // Opens the layout editor: a new layout with an empty original, or a change to original.
    function write(name, spec, original) {
        editor.write(name, spec, original);
    }

    // The widest a field's value can be written in the current base, in characters, so that a
    // chip keeps its width while the value changes.
    function valueChars(width) {
        const radix = calculator.radix;
        const digits = radix === 16 ? Math.ceil(width / 4) : radix === 8 ? Math.ceil(width / 3)
                     : radix === 2 ? width : Math.ceil(width * Math.LOG10E * Math.LN2);
        // The prefix, and in long values the separators every four digits.
        const prefix = radix === 10 ? 0 : 2;
        const separators = radix === 10 ? Math.floor((digits - 1) / 3) : Math.floor((digits - 1) / 4);
        return digits + prefix + separators;
    }

    implicitHeight: flow.implicitHeight

    TextMetrics {
        id: digit

        font.family: "monospace"
        font.pixelSize: 13 * theme.textScale
        text: "0"
    }

    // One line of the layout picker, with an action of its own on the right while hovered.
    component PickerRow: Rectangle {
        id: pickerRow

        property string label
        property bool current: false
        property bool quiet: false
        property string action: ""
        signal picked
        signal acted

        width: parent?.width ?? picker.availableWidth
        height: 28 * theme.textScale
        radius: Math.min(4, theme.radius)
        color: pickerHover.hovered ? theme.border : "transparent"

        HoverHandler {
            id: pickerHover

            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            // Takes the press for itself, so the tap that closes the menu isn't also a tap on
            // whatever the menu covered; and leaves a press on the row's action to the action.
            enabled: !actionHover.hovered
            gesturePolicy: TapHandler.ReleaseWithinBounds
            onTapped: {
                picker.close();
                pickerRow.picked();
            }
        }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: 8 * theme.textScale
            anchors.verticalCenter: parent.verticalCenter
            text: (pickerRow.current ? "✓  " : "    ") + pickerRow.label
            font.pixelSize: 13 * theme.textScale
            font.bold: pickerRow.current
            color: pickerRow.quiet ? theme.muted : theme.foreground
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 6 * theme.textScale
            anchors.verticalCenter: parent.verticalCenter
            visible: pickerRow.action !== "" && pickerHover.hovered
            leftPadding: 6 * theme.textScale
            rightPadding: 6 * theme.textScale
            topPadding: 2 * theme.textScale
            bottomPadding: 2 * theme.textScale
            text: pickerRow.action
            font.pixelSize: 11 * theme.textScale
            color: actionHover.hovered ? theme.accent : theme.muted

            HoverHandler {
                id: actionHover
            }
            TapHandler {
                // Over the row's own tap.
                grabPermissions: PointerHandler.CanTakeOverFromAnything
                onTapped: {
                    picker.close();
                    pickerRow.acted();
                }
            }
        }
    }

    component Separator: Rectangle {
        width: picker.availableWidth
        height: 1
        color: theme.border
    }

    Flow {
        id: flow

        width: parent.width
        spacing: 5 * theme.textScale

        // The picker, first on the line. Real mode always shows the double's layout.
        Rectangle {
            id: pickerButton

            objectName: "layoutPicker"
            width: pickerText.implicitWidth + 16 * theme.textScale
            height: 24 * theme.textScale
            radius: Math.min(4, theme.radius)
            color: pickerHover.hovered && !calculator.real ? theme.border : "transparent"
            border.color: theme.border

            Text {
                id: pickerText

                anchors.centerIn: parent
                text: (calculator.layout === "" ? "Layout" : calculator.layout) + (calculator.real ? "" : "  ▾")
                font.pixelSize: 12 * theme.textScale
                font.bold: calculator.layout !== ""
                color: calculator.layout === "" ? theme.faint : theme.muted
            }
            HoverHandler {
                id: pickerHover

                enabled: !calculator.real
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                enabled: !calculator.real
                onTapped: picker.open()
            }
            ToolTip.visible: pickerHover.hovered && !picker.opened
            ToolTip.text: calculator.layout === "" ? "Name the fields of a register or a format" : "Pick a layout"
            ToolTip.delay: 600

            Popup {
                id: picker

                objectName: "layoutMenu"
                // Modal, so a click on it, or the one outside that closes it, doesn't reach what's below.
                modal: true
                dim: false
                y: pickerButton.height + 4 * theme.textScale
                width: 240 * theme.textScale
                padding: 4 * theme.textScale
                // Kept inside the window, moved up if there isn't room below the button.
                margins: 8 * theme.textScale
                background: Rectangle {
                    radius: theme.radius
                    color: theme.surface
                    border.color: theme.border
                }
                contentItem: Column {
                    id: pickerColumn

                    spacing: 2

                    PickerRow {
                        id: noLayoutRow

                        label: "No layout"
                        quiet: true
                        current: calculator.layout === ""
                        onPicked: calculator.layout = ""
                    }
                    // At the top, where a long list of layouts can't push it out of sight.
                    PickerRow {
                        objectName: "newLayout"
                        label: "New layout…"
                        quiet: true
                        onPicked: editor.write("", "", "")
                    }
                    Separator {}
                    // The layouts, scrolling once there are more than the window has room for.
                    Flickable {
                        id: layoutScroll

                        // The window's height, less the margins, the padding and the rows above.
                        readonly property real room: (picker.parent?.Window.height ?? 600) - 2 * picker.margins
                                                     - picker.topPadding - picker.bottomPadding
                                                     - 2 * noLayoutRow.height - 1 - 3 * pickerColumn.spacing

                        width: picker.availableWidth
                        height: Math.min(layoutColumn.implicitHeight, Math.max(noLayoutRow.height * 3, room))
                        contentHeight: layoutColumn.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ScrollBar {
                            policy: layoutScroll.contentHeight > layoutScroll.height ? ScrollBar.AlwaysOn
                                                                                     : ScrollBar.AlwaysOff
                        }

                        Column {
                            id: layoutColumn

                            // Clear of the scroll bar, when there is one.
                            width: layoutScroll.width - (layoutScroll.ScrollBar.vertical.visible
                                                         ? layoutScroll.ScrollBar.vertical.width : 0)
                            spacing: 2

                            Repeater {
                                model: calculator.layouts

                                delegate: PickerRow {
                                    required property var modelData

                                    objectName: "layout " + modelData.name
                                    label: modelData.name
                                    current: calculator.layout === modelData.name
                                    // A built-in layout is a start for one's own; one's own can change.
                                    action: modelData.builtIn ? "copy" : "edit"
                                    onPicked: calculator.layout = modelData.name
                                    onActed: {
                                        if (modelData.builtIn)
                                            editor.write(modelData.name + " copy", modelData.spec, "");
                                        else
                                            editor.write(modelData.name, modelData.spec, modelData.name);
                                    }
                                }
                            }
                        }
                    }
                }
                onClosed: {
                    if (!editor.opened)
                        fieldChips.finished();
                }
            }
        }

        Repeater {
            model: calculator.fields

            delegate: Rectangle {
                id: chip

                required property var modelData
                readonly property bool flag: modelData.width === 1
                // Shown through a view, as an address or a time, in place of the number.
                readonly property bool viewed: (modelData.view ?? "") !== ""
                readonly property bool set: flag && !viewed && modelData.dec === "1"
                readonly property color tint: fieldChips.tints[modelData.color % 4] ?? theme.accent

                objectName: "field " + modelData.name
                width: chipRow.implicitWidth + 12 * theme.textScale
                height: 24 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: Qt.rgba(tint.r, tint.g, tint.b, chip.set ? 0.55 : chipHover.hovered ? 0.3 : 0.14)
                // Different from the pinned value.
                border.width: chip.modelData.changed ? 1 : 0
                border.color: theme.yellow

                Row {
                    id: chipRow

                    anchors.centerIn: parent
                    spacing: 5 * theme.textScale

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: chip.modelData.name
                        font.family: "monospace"
                        font.pixelSize: (chip.flag ? 12 : 11) * theme.textScale
                        font.bold: chip.set
                        color: chip.flag ? (chip.set ? theme.foreground : theme.muted) : theme.faint
                    }
                    // What its view makes of it; it takes the room the text needs.
                    Text {
                        visible: chip.viewed
                        anchors.verticalCenter: parent.verticalCenter
                        text: chip.modelData.view ?? ""
                        font.family: "monospace"
                        font.pixelSize: 13 * theme.textScale
                        color: (chip.modelData.viewError ?? "") !== "" ? theme.red : theme.foreground
                    }
                    // The value, at the widest it can be, so the chips don't move as it changes.
                    Text {
                        visible: !chip.flag && !chip.viewed
                        anchors.verticalCenter: parent.verticalCenter
                        width: digit.advanceWidth * fieldChips.valueChars(chip.modelData.width)
                        horizontalAlignment: Text.AlignRight
                        text: chip.modelData.value
                        font.family: "monospace"
                        font.pixelSize: 13 * theme.textScale
                        color: theme.foreground
                    }
                }

                HoverHandler {
                    id: chipHover

                    cursorShape: Qt.PointingHandCursor
                    onHoveredChanged: {
                        if (hovered)
                            fieldChips.highlighted(chip.modelData.high, chip.modelData.low);
                        else
                            fieldChips.highlighted(-1, -1);
                    }
                }
                TapHandler {
                    onTapped: {
                        if (chip.flag && !chip.viewed) {
                            // Flipping it makes the chips anew, this one too: after this handler.
                            const bit = chip.modelData.low;
                            Qt.callLater(() => calculator.FlipBit(bit));
                        } else {
                            valueEditor.edit(chip);
                        }
                    }
                }
                ToolTip.visible: chipHover.hovered && !valueEditor.opened
                ToolTip.text: chip.modelData.name + "  ·  "
                              + (chip.viewed ? (chip.flag ? "bit " + chip.modelData.low
                                                          : "bits " + chip.modelData.high + ":" + chip.modelData.low)
                                               + "  ·  " + chip.modelData.value + "  ·  click to set"
                                               + (chip.modelData.local !== "" ? "\n" + chip.modelData.local : "")
                                               + (chip.modelData.viewError !== "" ? "\n" + chip.modelData.viewError : "")
                                               + (chip.modelData.changed ? "\nwas " + chip.modelData.wasView + " when pinned" : "")
                                               + (chip.modelData.clipped ? "\nIts higher bits are above the word" : "")
                               : chip.flag ? "bit " + chip.modelData.low + "  ·  click to flip"
                                           : "bits " + chip.modelData.high + ":" + chip.modelData.low
                                             + (calculator.radix !== 10 ? "  ·  " + chip.modelData.dec : "")
                                             + "  ·  click to set")
                              + (!chip.viewed && chip.modelData.changed ? "\nwas " + chip.modelData.was + " when pinned" : "")
                              + (!chip.viewed && chip.modelData.clipped ? "\nIts higher bits are above the word" : "")
                ToolTip.delay: 500
            }
        }
    }

    // A wider field's new value, typed under its chip.
    Popup {
        id: valueEditor

        objectName: "fieldEditor"
        // Modal, so a click on it, or the one outside that closes it, doesn't reach what's below.
        modal: true
        dim: false
        property int high: 0
        property int low: 0
        property string name
        property string error: ""

        function edit(chip) {
            high = chip.modelData.high;
            low = chip.modelData.low;
            name = chip.modelData.name;
            error = "";
            const below = chip.mapToItem(fieldChips, 0, chip.height + 4 * theme.textScale);
            x = Math.max(0, Math.min(below.x, fieldChips.width - width));
            y = below.y;
            // In the view's own form when that can be typed back.
            valueInput.text = chip.modelData.typesView ? chip.modelData.view : chip.modelData.value;
            // Focus goes with the popup as it opens, so typing at once isn't lost; the selection
            // is made after it, since Qt 6.4 drops one made before.
            valueInput.focus = true;
            open();
            valueInput.selectAll();
        }

        width: 260 * theme.textScale
        padding: 8 * theme.textScale
        background: Rectangle {
            radius: theme.radius
            color: theme.surface
            border.color: theme.border
        }
        focus: true
        onClosed: fieldChips.finished()

        contentItem: ColumnLayout {
            spacing: 4 * theme.textScale

            Text {
                text: valueEditor.name + "  [" + valueEditor.high + ":" + valueEditor.low + "]  ·  Enter sets it"
                font.pixelSize: 11 * theme.textScale
                color: theme.faint
            }
            InputBox {
                id: valueInput

                objectName: "fieldValue"
                Layout.fillWidth: true
                monospace: true
                bad: valueEditor.error !== ""
                input.onTextEdited: valueEditor.error = ""
                onAccepted: {
                    valueEditor.error = calculator.SetField(valueEditor.high, valueEditor.low, text);
                    if (valueEditor.error === "")
                        valueEditor.close();
                }
                onEscaped: valueEditor.close()
            }
            Text {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                visible: valueEditor.error !== ""
                wrapMode: Text.WordWrap
                text: valueEditor.error
                font.pixelSize: 11 * theme.textScale
                color: theme.red
            }
        }
    }

    LayoutEditor {
        id: editor

        objectName: "layoutEditor"
        tints: fieldChips.tints
        onClosed: fieldChips.finished()
    }
}
