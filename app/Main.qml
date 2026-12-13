import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: window

    readonly property real textScale: theme.textScale

    // Types at the cursor, over any selection. An operator on an empty entry continues from the
    // last result, as typing one does.
    function type(text) {
        if (entry.text.trim() === "" && calculator.hasCommitted && /^ ?[-+*\/%&|^<>]/.test(text)) {
            entry.text = calculator.AnsEntryForm();
            entry.cursorPosition = entry.text.length;
        }
        if (entry.selectedText !== "")
            entry.remove(entry.selectionStart, entry.selectionEnd);
        const position = entry.cursorPosition;
        entry.insert(position, text);
        entry.cursorPosition = position + text.length;
        calculator.input = entry.text;
    }

    function act(action) {
        switch (action) {
        case "equals":
            calculator.Commit();
            break;
        case "clear":
            calculator.Clear();
            break;
        case "ans":
            type("ans");
            break;
        case "negate": {
            const current = entry.text.trim() !== "" ? entry.text.trim()
                          : calculator.hasCommitted ? calculator.AnsEntryForm() : "";
            entry.text = current === "" ? "-" : "-(" + current + ")";
            entry.cursorPosition = entry.text.length;
            calculator.input = entry.text;
            break;
        }
        case "backspace":
            if (entry.selectedText !== "") {
                entry.remove(entry.selectionStart, entry.selectionEnd);
            } else {
                // Operators are typed with spaces around them; they go with the operator.
                const end = entry.cursorPosition;
                let start = end;
                while (start > 0 && entry.text[start - 1] === " ")
                    --start;
                if (start > 0)
                    --start;
                while (start > 0 && entry.text[start - 1] === " ")
                    --start;
                entry.remove(start, end);
            }
            calculator.input = entry.text;
            break;
        }
        entry.forceActiveFocus();
    }

    width: 480
    height: 860
    minimumWidth: 440
    minimumHeight: 760
    visible: true
    title: "progcalc"
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    Shortcut {
        sequence: "Alt+H"
        onActivated: calculator.radix = 16
    }
    Shortcut {
        sequence: "Alt+D"
        onActivated: calculator.radix = 10
    }
    Shortcut {
        sequence: "Alt+O"
        onActivated: calculator.radix = 8
    }
    Shortcut {
        sequence: "Alt+B"
        onActivated: calculator.radix = 2
    }
    Shortcut {
        sequence: "Alt+W"
        onActivated: calculator.CycleBits()
    }
    Shortcut {
        sequence: "Alt+S"
        onActivated: calculator.isSigned = !calculator.isSigned
    }
    Shortcut {
        sequence: "Alt+R"
        onActivated: calculator.ToggleReal()
    }
    Shortcut {
        sequences: ["F1", "Ctrl+?", "Ctrl+/"]
        onActivated: shortcuts.open()
    }
    Shortcut {
        sequences: ["Ctrl+Q", "Ctrl+W"]
        onActivated: window.close()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14 * window.textScale
        spacing: 10 * window.textScale

        // The word: its size, signedness, and integer or floating point.
        RowLayout {
            Layout.fillWidth: true
            spacing: 8 * window.textScale

            SegmentedControl {
                visible: !calculator.real
                options: [
                    { label: "8", value: 8, hint: "Byte  ·  Alt+W cycles" },
                    { label: "16", value: 16, hint: "Word  ·  Alt+W cycles" },
                    { label: "32", value: 32, hint: "Dword  ·  Alt+W cycles" },
                    { label: "64", value: 64, hint: "Qword  ·  Alt+W cycles" }
                ]
                current: calculator.bits
                onChosen: value => calculator.bits = value
            }
            SegmentedControl {
                visible: !calculator.real
                options: [
                    { label: "U", value: false, hint: "Unsigned  ·  Alt+S" },
                    { label: "S", value: true, hint: "Signed (two's complement)  ·  Alt+S" }
                ]
                current: calculator.isSigned
                onChosen: value => calculator.isSigned = value
            }
            Text {
                visible: calculator.real
                text: "64-bit IEEE 754 double"
                font.pixelSize: 12 * window.textScale
                color: theme.muted
            }
            Item {
                Layout.fillWidth: true
            }
            SegmentedControl {
                options: [
                    { label: "INT", value: false, hint: "Integer  ·  Alt+R" },
                    { label: "FLOAT", value: true, hint: "Floating point  ·  Alt+R" }
                ]
                current: calculator.real
                onChosen: value => {
                    if (value !== calculator.real)
                        calculator.ToggleReal();
                }
            }
            Text {
                text: "?"
                font.pixelSize: 14 * window.textScale
                font.bold: true
                color: helpHover.hovered ? theme.foreground : theme.faint
                leftPadding: 4 * window.textScale

                HoverHandler {
                    id: helpHover

                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    onTapped: shortcuts.open()
                }
                ToolTip.visible: helpHover.hovered
                ToolTip.text: "Shortcuts  ·  F1"
                ToolTip.delay: 500
            }
        }

        // The display: the expression, and its result large beneath it.
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: display.implicitHeight + 24 * window.textScale
            radius: theme.radius
            color: theme.surface
            border.color: entry.activeFocus ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.5) : theme.border

            TapHandler {
                onTapped: entry.forceActiveFocus()
            }

            ColumnLayout {
                id: display

                anchors.fill: parent
                anchors.margins: 12 * window.textScale
                spacing: 2 * window.textScale

                Item {
                    Layout.fillWidth: true
                    implicitHeight: entry.implicitHeight

                    TextInput {
                        id: entry

                        anchors.fill: parent
                        horizontalAlignment: TextInput.AlignRight
                        clip: true
                        focus: true
                        font.family: "monospace"
                        font.pixelSize: 17 * window.textScale
                        color: theme.foreground
                        selectionColor: theme.accent
                        selectedTextColor: theme.accentForeground
                        selectByMouse: true
                        onTextEdited: calculator.input = text

                        Keys.onPressed: event => {
                            switch (event.key) {
                            case Qt.Key_Tab:
                                calculator.CycleRadix(1);
                                event.accepted = true;
                                return;
                            case Qt.Key_Backtab:
                                calculator.CycleRadix(-1);
                                event.accepted = true;
                                return;
                            case Qt.Key_Return:
                            case Qt.Key_Enter:
                                calculator.Commit();
                                event.accepted = true;
                                return;
                            case Qt.Key_Escape:
                                calculator.Clear();
                                event.accepted = true;
                                return;
                            }
                            // With nothing selected there is nothing to copy from the entry, so
                            // Ctrl+C copies the result instead.
                            if (event.matches(StandardKey.Copy) && selectedText === "") {
                                calculator.CopyResult();
                                copied.restart();
                                event.accepted = true;
                                return;
                            }
                            // An operator typed on an empty entry continues from the last result.
                            // The key itself is left to the field, which types it after the result.
                            if (text.length === 0 && calculator.hasCommitted && event.text.length === 1
                                    && "+-*/%&|^<>".indexOf(event.text) >= 0) {
                                text = calculator.AnsEntryForm();
                                cursorPosition = text.length;
                            }
                        }

                        Connections {
                            target: calculator

                            function onInputChanged() {
                                if (entry.text !== calculator.input)
                                    entry.text = calculator.input;
                            }
                        }
                    }
                    // Until something is typed, the expression that gave the result.
                    Text {
                        anchors.fill: parent
                        horizontalAlignment: Text.AlignRight
                        visible: entry.text === ""
                        text: calculator.lastExpression !== "" ? calculator.lastExpression + " ="
                                                               : "type an expression, or use the keys"
                        elide: Text.ElideLeft
                        font: entry.font
                        color: theme.faint
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 52 * window.textScale
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 16 * window.textScale
                    text: calculator.result
                    opacity: calculator.message !== "" ? 0.35 : 1
                    font.family: "monospace"
                    font.pixelSize: 40 * window.textScale
                    color: theme.foreground
                }

                // What happened: an error, or any flags, and copying.
                RowLayout {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 22 * window.textScale
                    spacing: 6 * window.textScale

                    Text {
                        Layout.fillWidth: true
                        visible: calculator.message !== ""
                        text: calculator.message
                        font.pixelSize: 12 * window.textScale
                        color: theme.red
                        elide: Text.ElideRight
                    }
                    Pill {
                        visible: calculator.message === "" && calculator.assignedName !== ""
                        text: "→ " + calculator.assignedName
                    }
                    Pill {
                        visible: calculator.message === "" && calculator.flags.indexOf("overflow") >= 0
                        text: "overflow"
                        tint: theme.red
                    }
                    Pill {
                        visible: calculator.message === "" && calculator.flags.indexOf("truncated") >= 0
                        text: "truncated"
                        tint: theme.yellow
                    }
                    Item {
                        Layout.fillWidth: calculator.message === ""
                    }
                    Text {
                        text: copied.running ? "Copied" : "Ctrl+C to copy"
                        font.pixelSize: 11 * window.textScale
                        color: copied.running ? theme.green : theme.faint

                        Timer {
                            id: copied

                            interval: 1200
                        }
                    }
                }
            }
        }

        // The value in every base; click one to type in it.
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Repeater {
                model: calculator.real ? [] : [
                    { label: "HEX", radix: 16 },
                    { label: "DEC", radix: 10 },
                    { label: "OCT", radix: 8 },
                    { label: "BIN", radix: 2 }
                ]

                delegate: ValueRow {
                    required property var modelData

                    Layout.fillWidth: true
                    label: modelData.label
                    value: modelData.radix === 16 ? calculator.hex
                         : modelData.radix === 10 ? calculator.dec
                         : modelData.radix === 8 ? calculator.oct
                         : calculator.bin
                    note: modelData.radix === 10 ? calculator.decNote : ""
                    active: calculator.radix === modelData.radix
                    onSelected: {
                        calculator.radix = modelData.radix;
                        entry.forceActiveFocus();
                    }
                    onCopy: calculator.CopyBase(modelData.radix)
                }
            }
            ValueRow {
                Layout.fillWidth: true
                visible: calculator.real
                label: "BITS"
                value: calculator.hex
                selectable: false
                onCopy: calculator.CopyBase(16)
            }
            ValueRow {
                Layout.fillWidth: true
                visible: calculator.real
                label: "IEEE"
                value: calculator.f64Fields
                selectable: false
                onCopy: calculator.CopyBase(0)
            }
        }

        BitGrid {
            objectName: "bitPad"
            Layout.fillWidth: true
            Layout.fillHeight: false
        }

        Keypad {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 4 * window.textScale
            onTyped: text => {
                window.type(text);
                entry.forceActiveFocus();
            }
            onActed: action => window.act(action)
        }
    }

    ShortcutsOverlay {
        id: shortcuts

        objectName: "shortcuts"
        onClosed: entry.forceActiveFocus()
    }
}
