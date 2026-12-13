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
        insert(text);
    }

    // Types a value or a name at the cursor, over any selection. Unlike type(), a leading minus
    // is the value's own sign, not an operator to continue from the last result with.
    function insert(text) {
        if (entry.selectedText !== "")
            entry.remove(entry.selectionStart, entry.selectionEnd);
        const position = entry.cursorPosition;
        entry.insert(position, text);
        entry.cursorPosition = position + text.length;
        calculator.input = entry.text;
    }

    // Calls a function on what there is: the selection, or else the whole entry, or else ans.
    // One that takes no value to work on (wraps false) only wraps a selection. The cursor is left
    // where the next argument goes, or after the call when there is none.
    function call(name, arity, wraps) {
        let start = entry.cursorPosition;
        let end = start;
        let inner = "";
        if (entry.selectedText !== "") {
            start = entry.selectionStart;
            end = entry.selectionEnd;
            inner = entry.selectedText.trim();
        } else if (wraps && entry.text.trim() !== "") {
            start = 0;
            end = entry.text.length;
            inner = entry.text.trim();
        } else if (wraps && entry.text.trim() === "" && calculator.hasCommitted) {
            start = 0;
            end = entry.text.length;
            inner = "ans";
        }
        const head = name + "(" + inner + (inner !== "" && arity > 1 ? ", " : "");
        entry.remove(start, end);
        entry.insert(start, head + ")");
        entry.cursorPosition = start + head.length + (inner !== "" && arity === 1 ? 1 : 0);
        calculator.input = entry.text;
        entry.forceActiveFocus();
    }

    // Wide enough for the history beside the operations and the variables.
    width: 700
    // Fitted to the content once it is laid out, so that nothing opens stretched.
    height: 760
    minimumWidth: 560
    // As short as the content fits in, with the keys at their smallest. When the content grows
    // past the window (a bigger word, a selection, more fields) the window grows to fit it.
    // The height the content needs with the operation keys at their smallest. Worked out after
    // each change rather than bound: growing the window from a binding on the content's height is
    // a binding loop to Qt 6.2, whose layouts redo their sizes as the window's height is set.
    property real neededHeight: 0
    function fitHeight() {
        neededHeight = Math.ceil(content.implicitHeight - operations.implicitHeight
                                 + operations.smallestHeight + 2 * content.anchors.margins);
        if (height < neededHeight)
            height = neededHeight;
    }
    minimumHeight: neededHeight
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
        sequence: "Ctrl+P"
        onActivated: calculator.TogglePin()
    }
    Shortcut {
        sequence: "Alt+T"
        onActivated: window.stepTheme(1)
    }
    Shortcut {
        sequence: "Alt+Shift+T"
        onActivated: window.stepTheme(-1)
    }

    // The theme follows the choice kept in the state, which outlives the run.
    Binding {
        target: theme
        property: "selected"
        value: calculator.colorTheme
    }

    function stepTheme(step) {
        calculator.colorTheme = theme.Neighbour(step);
        themeNotice.show();
    }
    Shortcut {
        sequences: ["F1", "Ctrl+?", "Ctrl+/"]
        onActivated: shortcuts.open()
    }
    Shortcut {
        sequences: ["Ctrl+Q", "Ctrl+W"]
        onActivated: window.close()
    }

    // Opens as tall as the content wants, the bottom row as tall as the operations, for the word
    // size it opens with. After that the size is the user's, and the history takes up the slack.
    Component.onCompleted: Qt.callLater(() => {
        fitHeight();
        height = Math.max(neededHeight, Math.ceil(content.implicitHeight + 2 * content.anchors.margins));
    })

    // The small heading above a column.
    component SectionLabel: Text {
        leftPadding: 2 * window.textScale
        font.pixelSize: 10 * window.textScale
        font.bold: true
        font.capitalization: Font.AllUppercase
        font.letterSpacing: 0.8 * window.textScale
        color: theme.faint
    }

    ColumnLayout {
        id: content

        // Calls made together are made once.
        onImplicitHeightChanged: Qt.callLater(window.fitHeight)
        anchors.fill: parent
        anchors.margins: 14 * window.textScale
        spacing: 10 * window.textScale

        // The word: its size, signedness, and integer or floating point.
        RowLayout {
            Layout.fillWidth: true
            spacing: 8 * window.textScale

            // The integer word; in float mode, a float or a double.
            SegmentedControl {
                objectName: "sizes"
                options: calculator.real ? [
                    { label: "32", value: 32, hint: "Float (single precision)  ·  Alt+W switches" },
                    { label: "64", value: 64, hint: "Double  ·  Alt+W switches" }
                ] : [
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
                text: calculator.bits === 32 ? "32-bit IEEE 754 float" : "64-bit IEEE 754 double"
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

                        objectName: "entry"
                        anchors.fill: parent
                        horizontalAlignment: TextInput.AlignRight
                        clip: true
                        focus: true
                        font.family: "monospace"
                        font.pixelSize: 17 * window.textScale
                        color: theme.foreground
                        selectionColor: theme.selection
                        selectedTextColor: theme.foreground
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
                            case Qt.Key_Up:
                            case Qt.Key_Down:
                                // The entry follows the calculator's input as it changes, so the
                                // cursor goes to the end once it has.
                                if (event.key === Qt.Key_Up ? calculator.HistoryPrevious()
                                                            : calculator.HistoryNext())
                                    cursorPosition = text.length;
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
                                                               : "type an expression"
                        elide: Text.ElideLeft
                        font: entry.font
                        color: theme.faint
                    }
                }

                Text {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44 * window.textScale
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: 16 * window.textScale
                    text: calculator.result
                    opacity: calculator.message !== "" ? 0.35 : 1
                    font.family: "monospace"
                    font.pixelSize: 34 * window.textScale
                    color: calculator.negative ? theme.negative : theme.foreground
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
                        objectName: "pinButton"
                        text: calculator.pinned ? "unpin  ·  Ctrl+P" : "pin to compare  ·  Ctrl+P"
                        font.pixelSize: 11 * window.textScale
                        color: pinHover.hovered ? theme.foreground : theme.faint
                        rightPadding: 10 * window.textScale

                        HoverHandler {
                            id: pinHover

                            cursorShape: Qt.PointingHandCursor
                        }
                        TapHandler {
                            onTapped: {
                                calculator.TogglePin();
                                entry.forceActiveFocus();
                            }
                        }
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

        // How the result differs from the pinned value, while one is pinned.
        CompareBar {
            objectName: "compare"
            Layout.fillWidth: true
            // Its height follows its width; it mustn't feed a width back to the layout.
            Layout.preferredWidth: 1
            visible: calculator.pinned
            onFinished: entry.forceActiveFocus()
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
                    negative: modelData.radix === 10 && calculator.negative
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
            id: bitPad

            objectName: "bitPad"
            Layout.fillWidth: true
            Layout.fillHeight: false
            // Over what follows, which a hovered bit's details float over.
            z: 1
            onDone: entry.forceActiveFocus()
        }

        // The operations, the variables and the history, side by side under their labels.
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8 * window.textScale

            ColumnLayout {
                Layout.fillWidth: false
                Layout.fillHeight: true
                spacing: 4 * window.textScale

                SectionLabel {
                    text: "Operations"
                }
                Operations {
                    id: operations

                    objectName: "operations"
                    // Float mode has a different number of keys.
                    onSmallestHeightChanged: Qt.callLater(window.fitHeight)
                    Layout.fillHeight: true
                    Layout.alignment: Qt.AlignTop
                    onTyped: text => {
                        window.type(text);
                        entry.forceActiveFocus();
                    }
                    onCalled: (name, arity, wraps) => window.call(name, arity, wraps)
                }
            }
            ColumnLayout {
                // A set width: one filled by its list would otherwise share the history's room.
                Layout.fillWidth: false
                Layout.preferredWidth: 150 * window.textScale
                Layout.fillHeight: true
                spacing: 4 * window.textScale

                SectionLabel {
                    text: "Variables"
                }
                VariableList {
                    objectName: "variables"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    onInserted: text => {
                        window.insert(text);
                        entry.forceActiveFocus();
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 4 * window.textScale

                SectionLabel {
                    text: "History"
                }
                HistoryList {
                    objectName: "history"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    onRecalled: index => {
                        calculator.RecallHistory(index);
                        entry.cursorPosition = entry.text.length;
                        entry.forceActiveFocus();
                    }
                    onInserted: text => {
                        window.insert(text);
                        entry.forceActiveFocus();
                    }
                }
            }
        }
    }

    ShortcutsOverlay {
        id: shortcuts

        objectName: "shortcuts"
        onClosed: entry.forceActiveFocus()
    }

    // The theme's name, for a moment after Alt+T.
    Rectangle {
        id: themeNotice

        objectName: "themeNotice"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24 * window.textScale
        width: noticeText.implicitWidth + 32 * window.textScale
        height: noticeText.implicitHeight + 16 * window.textScale
        radius: Math.min(6, theme.radius)
        color: theme.surface
        border.color: theme.accent
        opacity: 0
        visible: opacity > 0

        function show() {
            fade.stop();
            opacity = 1;
            hold.restart();
        }

        Text {
            id: noticeText

            anchors.centerIn: parent
            text: "Theme: " + theme.name + "  ·  Alt+T"
            color: theme.foreground
            font.pixelSize: 13 * window.textScale
        }
        Timer {
            id: hold

            interval: 1400
            onTriggered: fade.start()
        }
        NumberAnimation {
            id: fade

            target: themeNotice
            property: "opacity"
            to: 0
            duration: 300
        }
    }
}
