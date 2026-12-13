import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: window

    readonly property string mono: "monospace"
    readonly property var bases: [[16, "HEX"], [10, "DEC"], [8, "OCT"], [2, "BIN"]]

    width: 640
    height: 360
    visible: true
    title: "progcalc"
    Material.theme: Material.Dark
    Material.accent: Material.Amber

    Shortcut {
        sequence: "Ctrl+B"
        onActivated: calculator.CycleBits()
    }
    Shortcut {
        sequence: "Ctrl+S"
        onActivated: calculator.isSigned = !calculator.isSigned
    }
    Shortcut {
        sequence: "Ctrl+F"
        onActivated: calculator.ToggleReal()
    }
    Shortcut {
        sequence: "Ctrl+Shift+C"
        onActivated: calculator.CopyResult()
    }
    Shortcut {
        sequence: "Ctrl+Q"
        onActivated: Qt.quit()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12

        TextField {
            id: entry

            Layout.fillWidth: true
            focus: true
            font.family: window.mono
            font.pixelSize: 18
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
                // An operator typed on an empty entry continues from the last result. The key itself
                // is left to the field, which types it after the result.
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

        RowLayout {
            Layout.fillWidth: true
            spacing: 16

            Label {
                Layout.fillWidth: calculator.message !== ""
                text: calculator.message !== "" ? calculator.message : calculator.result
                font.family: window.mono
                font.pixelSize: 22
                font.italic: calculator.message !== ""
                color: calculator.message !== "" ? Material.hintTextColor : Material.accent
                elide: Text.ElideRight
            }
            Label {
                visible: calculator.message === "" && calculator.assignedName !== ""
                text: "→ " + calculator.assignedName
                font.pixelSize: 16
                color: Material.hintTextColor
            }
            Label {
                visible: calculator.message === "" && calculator.flags !== ""
                text: calculator.flags
                font.pixelSize: 16
                color: Material.color(Material.Orange)
            }
            Item {
                Layout.fillWidth: true
                visible: calculator.message === ""
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: window.bases

                RowLayout {
                    id: baseRow

                    required property var modelData
                    readonly property int radix: modelData[0]
                    readonly property bool active: calculator.radix === radix

                    Layout.fillWidth: true
                    spacing: 12

                    Label {
                        Layout.preferredWidth: 48
                        Layout.alignment: Qt.AlignTop
                        horizontalAlignment: Text.AlignHCenter
                        padding: 3
                        text: baseRow.modelData[1]
                        font.family: window.mono
                        font.pixelSize: 14
                        font.bold: baseRow.active
                        color: baseRow.active ? Material.background : Material.hintTextColor
                        background: Rectangle {
                            color: baseRow.active ? Material.accent : "transparent"
                            radius: 3
                        }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                calculator.radix = baseRow.radix;
                                entry.forceActiveFocus();
                            }
                        }
                    }
                    TextEdit {
                        // Only binary is long enough to wrap; the decimal line leaves room for its note.
                        Layout.fillWidth: baseRow.radix !== 10
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        text: baseRow.radix === 16 ? calculator.hex
                            : baseRow.radix === 10 ? calculator.dec
                            : baseRow.radix === 8 ? calculator.oct
                            : calculator.bin
                        font.family: window.mono
                        font.pixelSize: 15
                        color: Material.foreground
                        selectionColor: Material.accent
                        selectedTextColor: Material.background
                    }
                    Label {
                        visible: baseRow.radix === 10 && calculator.decNote !== ""
                        Layout.alignment: Qt.AlignTop
                        text: calculator.decNote
                        font.family: window.mono
                        font.pixelSize: 13
                        color: Material.hintTextColor
                    }
                    Item {
                        visible: baseRow.radix === 10
                        Layout.fillWidth: true
                    }
                }
            }

            // In real mode the panels show the double's bits; this line shows the double itself.
            RowLayout {
                visible: calculator.real
                Layout.fillWidth: true
                Layout.topMargin: 6
                spacing: 12

                Label {
                    Layout.preferredWidth: 48
                    horizontalAlignment: Text.AlignHCenter
                    padding: 3
                    text: "F64"
                    font.family: window.mono
                    font.pixelSize: 14
                    color: Material.hintTextColor
                }
                TextEdit {
                    readOnly: true
                    selectByMouse: true
                    text: calculator.f64
                    font.family: window.mono
                    font.pixelSize: 15
                    color: Material.foreground
                    selectionColor: Material.accent
                    selectedTextColor: Material.background
                }
                Label {
                    Layout.fillWidth: true
                    text: calculator.f64Fields
                    font.family: window.mono
                    font.pixelSize: 13
                    color: Material.hintTextColor
                    elide: Text.ElideRight
                }
            }
        }

        Item {
            Layout.fillHeight: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 4

            Button {
                visible: !calculator.real
                flat: true
                focusPolicy: Qt.NoFocus
                text: calculator.bits + "-bit"
                onClicked: calculator.CycleBits()
            }
            Button {
                visible: !calculator.real
                flat: true
                focusPolicy: Qt.NoFocus
                text: calculator.isSigned ? "signed" : "unsigned"
                onClicked: calculator.isSigned = !calculator.isSigned
            }
            Button {
                flat: true
                focusPolicy: Qt.NoFocus
                text: calculator.real ? "real (64-bit double)" : "integer"
                onClicked: calculator.ToggleReal()
            }
            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: "Enter commit · Tab base · Ctrl+B size · Ctrl+S sign · Ctrl+F real · Ctrl+Shift+C copy · Esc clear"
                font.pixelSize: 11
                color: Material.hintTextColor
                elide: Text.ElideLeft
            }
        }
    }
}
