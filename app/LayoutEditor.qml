import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Writes a layout of the user's own, or changes one: its name and its fields, checked as they
// are typed, with the fields shown as they read.
Popup {
    id: editor

    // The name the layout had, empty for a new one; the tints the bit pad gives fields.
    property string original: ""
    property var tints: []
    readonly property var check: calculator.CheckLayout(nameField.text, specField.text, original)
    readonly property bool ready: check.nameError === "" && check.specError === ""

    // Starts writing: a new layout with an empty original, or a change to original.
    function write(name, spec, original) {
        nameField.text = name;
        specField.text = spec;
        editor.original = original;
        deleteButton.confirming = false;
        // Focus goes with the popup as it opens, so typing at once isn't lost: to the name, or
        // for a layout that has one, its fields.
        (name === "" ? nameField : specField).focus = true;
        open();
    }

    function save() {
        if (calculator.SaveLayout(nameField.text, specField.text, original) === "")
            close();
    }

    anchors.centerIn: Overlay.overlay
    focus: true
    width: Math.min(420 * theme.textScale, Overlay.overlay.width - 24)
    modal: true
    padding: 18 * theme.textScale

    background: Rectangle {
        color: theme.surface
        border.color: theme.border
        radius: theme.radius
    }

    ColumnLayout {
        width: parent.width
        spacing: 4 * theme.textScale

        Text {
            Layout.bottomMargin: 8 * theme.textScale
            text: editor.original === "" ? "New layout" : "Change " + editor.original
            font.pixelSize: 16 * theme.textScale
            font.bold: true
            color: theme.foreground
        }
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
            onEscaped: editor.close()
        }
        Text {
            // Only once there is something to say it about.
            visible: nameField.text !== "" && editor.check.nameError !== ""
            text: editor.check.nameError
            font.pixelSize: 11 * theme.textScale
            color: theme.red
        }
        Text {
            Layout.topMargin: 6 * theme.textScale
            text: "Fields  ·  NAME[bit] or NAME[hi:lo], separated by spaces"
            font.pixelSize: 11 * theme.textScale
            color: theme.faint
        }
        // How to show a field as more than a number.
        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            wrapMode: Text.WordWrap
            text: "After a field, \"as\" shows it another way: ip4, mac, time (UTC), time_ms, signed, char, "
                  + "{0 idle, 1 rx}, or (x * 0.5 - 40) \"°C\", where x is its value and other fields go by name"
            font.pixelSize: 11 * theme.textScale
            color: theme.faint
        }
        InputBox {
            id: specField

            objectName: "layoutSpec"
            Layout.fillWidth: true
            placeholder: "EN[0] MODE[3:1] DIV[15:8]"
            monospace: true
            wrap: true
            bad: text.trim() !== "" && editor.check.specError !== ""
            onAccepted: editor.save()
            onEscaped: editor.close()
        }
        // What it reads as, or why it doesn't.
        Text {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            visible: specField.text.trim() !== "" && editor.check.specError !== ""
            wrapMode: Text.WordWrap
            text: editor.check.specError
            font.pixelSize: 11 * theme.textScale
            color: theme.red
        }
        Flow {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.topMargin: 2 * theme.textScale
            visible: editor.check.specError === ""
            spacing: 6 * theme.textScale

            Repeater {
                model: editor.check.fields

                delegate: Rectangle {
                    required property var modelData

                    // No wider than the editor; a long error is cut short here and given in full below.
                    width: Math.min(chipText.implicitWidth + 12 * theme.textScale, parent.width)
                    height: chipText.implicitHeight + 6 * theme.textScale
                    radius: Math.min(4, theme.radius)
                    color: {
                        const tint = editor.tints[modelData.color % 4] ?? theme.accent;
                        return Qt.rgba(tint.r, tint.g, tint.b, 0.2);
                    }

                    Text {
                        id: chipText

                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.width - 12 * theme.textScale)
                        elide: Text.ElideRight
                        // With what its view makes of the result now, so a wrong one shows.
                        text: modelData.name + " " + (modelData.high === modelData.low ? modelData.low
                                                      : modelData.high + ":" + modelData.low)
                              + (modelData.view !== "" ? "  →  " + modelData.view : "")
                              + (modelData.viewError !== "" ? "  " + modelData.viewError : "")
                        font.family: "monospace"
                        font.pixelSize: 11 * theme.textScale
                        color: modelData.viewError !== "" ? theme.red : theme.foreground
                    }
                }
            }
        }
        // Why a view can't be worked out for the result now, in full.
        Text {
            readonly property string errors: (editor.check.fields ?? [])
                .filter(field => field.viewError !== "")
                .map(field => field.name + ": " + field.viewError).join("\n")

            Layout.fillWidth: true
            Layout.preferredWidth: 1
            visible: editor.check.specError === "" && errors !== ""
            wrapMode: Text.WordWrap
            text: errors
            font.pixelSize: 11 * theme.textScale
            color: theme.red
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 14 * theme.textScale
            spacing: 6 * theme.textScale

            // Deleting can't be undone, so the first click only asks.
            TextButton {
                id: deleteButton

                property bool confirming: false

                visible: editor.original !== ""
                label: confirming ? "Delete " + editor.original + "?" : "Delete"
                danger: confirming
                onActivated: {
                    if (confirming) {
                        calculator.DeleteLayout(editor.original);
                        editor.close();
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
                onActivated: editor.close()
            }
            TextButton {
                objectName: "saveLayout"
                label: "Save"
                hint: "Enter"
                strong: true
                enabled: editor.ready
                onActivated: editor.save()
            }
        }
    }
}
