import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The word bit by bit, 16 to a row with the highest bits on top, each nibble's hex digit under it
// and the row's end bit numbers beside it. The fields of the shown layout are tinted apart (in real
// mode, the double's sign, exponent and mantissa).
//
// Clicking a bit flips it. Dragging across bits, or Shift+clicking, selects a run of them, and
// the line underneath reads the run as a number and offers to change it. Without a selection it
// describes the bit under the pointer.
ColumnLayout {
    id: pad

    readonly property string bits: calculator.bitString
    readonly property int wordBits: bits.length
    readonly property int rowBits: Math.min(16, wordBits)
    readonly property int firstSet: bits.indexOf("1")
    // Zeros above the highest set bit are drawn quieter, as padding rather than value.
    readonly property int highestSetBit: firstSet < 0 ? 0 : wordBits - 1 - firstSet
    readonly property real cellWidth: 20 * theme.textScale
    readonly property real cellHeight: 22 * theme.textScale
    readonly property real labelWidth: 22 * theme.textScale

    property int selectionHigh: -1
    property int selectionLow: -1
    readonly property bool hasSelection: selectionHigh >= 0
    property int hoveredBit: -1
    // The bit a Shift+click selects from: the last one clicked or dragged from.
    property int anchorBit: -1
    // Every cell, to find the one under the pointer while dragging across them.
    property var cells: []

    // The pinned bits, while something is pinned; bits that differ from them are coloured.
    readonly property string pinBits: calculator.pinBitString
    readonly property var fields: calculator.fields
    readonly property var bitFields: calculator.bitFields
    readonly property bool hasFields: fields.length > 0
    // Taken in turn by the fields, top first; the Fields panel's swatches use them too.
    readonly property var fieldTints: [theme.blue, theme.yellow, theme.green, theme.magenta]
    // A run of bits shown more strongly, while its field is hovered in the Fields panel.
    property int highlightHigh: -1
    property int highlightLow: -1

    // Done with the keyboard in the fields; the entry can have it back.
    signal done

    // What the details line reads. Naming bits ties it to the value, so it follows every change.
    readonly property var details: bits.length === 0 ? ({})
                                 : hasSelection ? calculator.BitRange(selectionHigh, selectionLow)
                                 : hoveredBit >= 0 ? calculator.BitRange(hoveredBit, hoveredBit)
                                 : ({})

    function select(from, to) {
        selectionHigh = Math.max(from, to);
        selectionLow = Math.min(from, to);
    }

    function clearSelection() {
        selectionHigh = -1;
        selectionLow = -1;
    }

    function cellAt(x, y) {
        for (const cell of cells) {
            const point = cell.mapFromItem(cellArea, x, y);
            if (point.x >= 0 && point.y >= 0 && point.x < cell.width && point.y < cell.height)
                return cell.bit;
        }
        return -1;
    }

    // The field a bit is in, or null.
    function fieldOf(bit) {
        // The two lists change together, but their bindings update one after the other.
        const index = bitFields[bit];
        return index === undefined || index < 0 ? null : fields[index] ?? null;
    }

    function fieldColor(field, strength) {
        const tint = fieldTints[field.color % fieldTints.length];
        return Qt.rgba(tint.r, tint.g, tint.b, strength);
    }

    // How the details name a field: its name, its bits if more than one, and its value.
    function fieldText(field) {
        return !field ? "" : field.name + (field.width > 1 ? " [" + field.high + ":" + field.low + "] = "
                                                                     + ((field.view ?? "") !== "" ? field.view : field.value)
                                                    : "");
    }

    spacing: 8 * theme.textScale
    onWordBitsChanged: clearSelection()
    // A chip hovered as the fields are made anew never says it was left.
    onFieldsChanged: {
        highlightHigh = -1;
        highlightLow = -1;
    }

    // One label and value of the details, as rich text: a value is a link, and clicking it copies
    // it. Empty values are left out.
    function datum(label, value, strong) {
        if (value === undefined || value === "")
            return "";
        return "<span style='color:" + theme.faint + "; font-size:" + Math.round(11 * theme.textScale) + "px'>"
             + label + "</span>&nbsp;<a href='" + value + "' style='text-decoration:none; font-family:monospace; color:"
             + (strong ? theme.accent : theme.foreground) + (strong ? "; font-weight:bold" : "") + "'>" + value + "</a>";
    }

    // The details of one bit, from BitRange(bit, bit), naming field (by default, the bit's own).
    function bitText(bit, range, field) {
        return line([
            datum("bit", String(bit), true),
            datum("is", bits.charAt(wordBits - 1 - bit)),
            datum("weight", range.weightHex),
            datum("=", range.weightDec),
            datum("byte " + (range.byte ?? ""), range.byteValue),
            datum("was", range.was),
            datum("field", fieldText(field === undefined ? fieldOf(bit) : field))
        ]);
    }

    // The pairs of a line, kept whole: a line breaks only between them.
    function line(data) {
        return data.filter(text => text !== "").join("&nbsp;&nbsp;&nbsp; ");
    }

    // Lines of details, centred under the bits even when they wrap.
    component Details: Text {
        id: details

        Layout.fillWidth: true
        // A nominal preferred width, so the layout gives the text the pad's width rather than
        // reading it back from the text, whose size follows its wrapping (which made the pad jump).
        Layout.preferredWidth: 1
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        textFormat: Text.RichText
        font.pixelSize: 13 * theme.textScale
        color: theme.foreground
        onLinkActivated: link => {
            calculator.Copy(link);
            copied.restart();
        }

        HoverHandler {
            cursorShape: details.hoveredLink !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
        }
        Timer {
            id: copied

            interval: 900
        }
        ToolTip.visible: hoveredLink !== "" || copied.running
        ToolTip.text: copied.running ? "Copied" : "Copy " + hoveredLink
        ToolTip.delay: 300
    }

    // A small action on the selection.
    component Action: Rectangle {
        id: action

        property string label
        property string hint: ""

        signal activated

        implicitWidth: actionText.implicitWidth + 14 * theme.textScale
        implicitHeight: actionText.implicitHeight + 8 * theme.textScale
        radius: Math.min(4, theme.radius)
        color: actionHover.hovered ? theme.border : theme.surface

        Text {
            id: actionText

            anchors.centerIn: parent
            text: action.label
            font.pixelSize: 12 * theme.textScale
            color: actionHover.hovered ? theme.foreground : theme.muted
        }
        HoverHandler {
            id: actionHover

            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            onTapped: action.activated()
        }
        ToolTip.visible: actionHover.hovered && hint !== ""
        ToolTip.text: hint
        ToolTip.delay: 500
    }

    Item {
        id: cellArea

        objectName: "cellArea"

        Layout.alignment: Qt.AlignHCenter
        implicitWidth: rows.implicitWidth
        implicitHeight: rows.implicitHeight

        Column {
            id: rows

            spacing: 6 * theme.textScale

            Repeater {
                model: pad.wordBits / pad.rowBits

                delegate: Row {
                    id: bitRow

                    required property int index
                    readonly property int highBit: pad.wordBits - 1 - index * pad.rowBits

                    spacing: 8 * theme.textScale

                    Text {
                        width: pad.labelWidth - 8 * theme.textScale
                        height: pad.cellHeight
                        horizontalAlignment: Text.AlignRight
                        verticalAlignment: Text.AlignVCenter
                        text: bitRow.highBit
                        font.family: "monospace"
                        font.pixelSize: 10 * theme.textScale
                        color: theme.faint
                    }

                    Repeater {
                        model: pad.rowBits / 4

                        delegate: Column {
                            id: nibble

                            required property int index
                            readonly property int highBit: bitRow.highBit - index * 4
                            readonly property string digits: pad.bits.substr(pad.wordBits - 1 - highBit, 4)
                            readonly property bool hovered: pad.hoveredBit <= highBit && pad.hoveredBit > highBit - 4

                            spacing: 1

                            Row {
                                spacing: 2

                                Repeater {
                                    model: 4

                                    delegate: Rectangle {
                                        id: cell

                                        required property int index
                                        readonly property int bit: nibble.highBit - index
                                        readonly property bool set: nibble.digits.charAt(index) === "1"
                                        readonly property bool selected: pad.hasSelection && bit <= pad.selectionHigh
                                                                         && bit >= pad.selectionLow
                                        readonly property var field: pad.fieldOf(bit)
                                        // Different from the pinned value: turned on, or off.
                                        readonly property bool changed: pad.pinBits !== ""
                                            && pad.pinBits.charAt(pad.wordBits - 1 - bit) !== (set ? "1" : "0")
                                        readonly property bool highlighted: bit <= pad.highlightHigh
                                                                            && bit >= pad.highlightLow

                                        width: pad.cellWidth
                                        height: pad.cellHeight
                                        radius: Math.min(3, theme.radius)
                                        color: selected ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.42)
                                             : changed ? (set ? Qt.rgba(theme.green.r, theme.green.g, theme.green.b, 0.35)
                                                              : Qt.rgba(theme.red.r, theme.red.g, theme.red.b, 0.3))
                                             : field !== null ? pad.fieldColor(field, highlighted ? 0.45 : 0.16)
                                             : set ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.2)
                                             : "transparent"
                                        border.width: pad.hoveredBit === bit || highlighted ? 1 : 0
                                        border.color: highlighted && field !== null ? pad.fieldTints[field.color % 4]
                                                                                    : theme.accent

                                        Component.onCompleted: pad.cells.push(cell)
                                        Component.onDestruction: {
                                            const at = pad.cells.indexOf(cell);
                                            if (at >= 0)
                                                pad.cells.splice(at, 1);
                                        }

                                        Text {
                                            anchors.centerIn: parent
                                            text: cell.set ? "1" : "0"
                                            font.family: "monospace"
                                            font.pixelSize: 14 * theme.textScale
                                            font.bold: cell.set || cell.changed
                                            color: cell.selected ? theme.foreground
                                                 : cell.changed ? (cell.set ? theme.green : theme.red)
                                                 : cell.set ? (cell.field !== null ? theme.foreground : theme.accent)
                                                 : cell.bit > pad.highestSetBit && !pad.hasFields ? theme.faint
                                                 : theme.muted
                                        }
                                    }
                                }
                            }
                            // The nibble's hex digit.
                            Text {
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                text: parseInt(nibble.digits, 2).toString(16).toUpperCase()
                                font.family: "monospace"
                                font.pixelSize: 11 * theme.textScale
                                font.bold: nibble.hovered
                                color: nibble.hovered ? theme.accent
                                     : nibble.highBit > pad.highestSetBit && !pad.hasFields ? theme.faint
                                     : theme.muted
                            }
                        }
                    }

                    Text {
                        width: pad.labelWidth - 8 * theme.textScale
                        height: pad.cellHeight
                        verticalAlignment: Text.AlignVCenter
                        text: bitRow.highBit - pad.rowBits + 1
                        font.family: "monospace"
                        font.pixelSize: 10 * theme.textScale
                        color: theme.faint
                    }
                }
            }
        }

        // One handler for the whole pad, so a drag can run from one bit across the others.
        MouseArea {
            property int pressedBit: -1
            property bool dragged: false

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: pad.hoveredBit >= 0 ? Qt.PointingHandCursor : Qt.ArrowCursor

            onPressed: mouse => {
                pressedBit = pad.cellAt(mouse.x, mouse.y);
                dragged = false;
                if (pressedBit < 0) {
                    pad.clearSelection();
                } else if ((mouse.modifiers & Qt.ShiftModifier) && pad.anchorBit >= 0) {
                    pad.select(pad.anchorBit, pressedBit);
                    dragged = true;
                }
            }
            onPositionChanged: mouse => {
                const bit = pad.cellAt(mouse.x, mouse.y);
                pad.hoveredBit = bit;
                if (pressed && pressedBit >= 0 && bit >= 0 && (dragged || bit !== pressedBit)) {
                    dragged = true;
                    pad.anchorBit = pressedBit;
                    pad.select(pressedBit, bit);
                }
            }
            onReleased: mouse => {
                if (!dragged && pressedBit >= 0 && pad.cellAt(mouse.x, mouse.y) === pressedBit) {
                    calculator.FlipBit(pressedBit);
                    pad.anchorBit = pressedBit;
                }
                pressedBit = -1;
            }
            onExited: pad.hoveredBit = -1
        }
    }

    // The layout picker and the fields.
    FieldChips {
        objectName: "fieldChips"
        Layout.fillWidth: true
        // Its height follows its width; it mustn't feed a width back to the layout.
        Layout.preferredWidth: 1
        tints: pad.fieldTints
        onHighlighted: (high, low) => {
            pad.highlightHigh = high;
            pad.highlightLow = low;
        }
        onFinished: pad.done()
    }

    // The details: the selection read as a number, or the bit under the pointer, centred under
    // the bits. A bit's details float over the line of hints and what is below it, so hovering
    // takes no room and moves nothing; a selection, made on purpose, takes the room it needs.
    ColumnLayout {
        id: detailsColumn

        Layout.fillWidth: true
        Layout.fillHeight: false
        spacing: 6 * theme.textScale

        Details {
            visible: pad.hasSelection
            text: pad.line([
                pad.datum("bits", pad.selectionHigh === pad.selectionLow ? String(pad.selectionHigh)
                                                                         : pad.selectionHigh + ":" + pad.selectionLow, true),
                pad.datum("width", String(pad.details.width ?? "")),
                pad.datum("ones", String(pad.details.ones ?? "")),
                pad.datum("mask", pad.details.mask),
                pad.datum("hex", pad.details.hex),
                pad.datum("dec", pad.details.dec),
                // Only when it differs from the unsigned reading.
                pad.datum("signed", pad.details.signed !== pad.details.dec ? pad.details.signed : ""),
                pad.datum("oct", pad.details.oct),
                pad.datum("was", pad.details.was)
            ])
        }
        Row {
            Layout.alignment: Qt.AlignHCenter
            visible: pad.hasSelection
            spacing: 4 * theme.textScale

            Action {
                label: "Set"
                hint: "Set the selected bits to 1"
                onActivated: calculator.ChangeBits(pad.selectionHigh, pad.selectionLow, "set")
            }
            Action {
                label: "Clear"
                hint: "Clear the selected bits to 0"
                onActivated: calculator.ChangeBits(pad.selectionHigh, pad.selectionLow, "clear")
            }
            Action {
                label: "Invert"
                hint: "Flip every selected bit"
                onActivated: calculator.ChangeBits(pad.selectionHigh, pad.selectionLow, "invert")
            }
            Action {
                label: "Extract"
                hint: "Keep only the selected bits, shifted down to bit 0"
                onActivated: {
                    calculator.ChangeBits(pad.selectionHigh, pad.selectionLow, "extract");
                    pad.clearSelection();
                }
            }
            Action {
                label: "×"
                hint: "Clear the selection"
                onActivated: pad.clearSelection()
            }
        }

        // The hints, and over them the hovered bit's details.
        Item {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            implicitHeight: hints.implicitHeight
            visible: !pad.hasSelection

            Text {
                id: hints

                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
                opacity: pad.hoveredBit < 0 ? 1 : 0
                text: "hover a bit for details  ·  click to flip  ·  drag to select"
                font.pixelSize: 11 * theme.textScale
                color: theme.faint
            }
            Rectangle {
                objectName: "hoverDetails"
                visible: pad.hoveredBit >= 0
                y: -4 * theme.textScale
                width: parent.width
                height: hoverText.implicitHeight + 8 * theme.textScale
                radius: Math.min(4, theme.radius)
                color: theme.surface
                border.color: theme.border

                Details {
                    id: hoverText

                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 6 * theme.textScale
                    text: pad.hoveredBit < 0 ? "" : pad.bitText(pad.hoveredBit, pad.details)
                }
            }
        }
    }
}
