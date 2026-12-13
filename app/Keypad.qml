import QtQuick
import QtQuick.Layouts

// The keys, six to a row. Digits a base can't use are greyed out, and in real mode the bitwise
// keys give way to the real functions. A key either types text or acts.
GridLayout {
    id: keypad

    // Typed at the cursor: text such as " + " or "rol(".
    signal typed(string text)
    // equals, clear, backspace, negate or ans.
    signal acted(string action)

    readonly property var integerTop: [
        { label: "rol", type: "rol(", kind: "function" },
        { label: "ror", type: "ror(", kind: "function" },
        { label: "pop", type: "popcount(", kind: "function" },
        { label: "clz", type: "clz(", kind: "function" },
        { label: "ctz", type: "ctz(", kind: "function" },
        { label: "bswap", type: "bswap(", kind: "function" },
        { label: "AND", hint: "&", type: " & ", kind: "operator" },
        { label: "OR", hint: "|", type: " | ", kind: "operator" },
        { label: "XOR", hint: "^", type: " ^ ", kind: "operator" },
        { label: "NOT", hint: "~", type: "~", kind: "operator" },
        { label: "<<", type: " << ", kind: "operator" },
        { label: ">>", type: " >> ", kind: "operator" }
    ]
    readonly property var realTop: [
        { label: "sqrt", type: "sqrt(", kind: "function" },
        { label: "floor", type: "floor(", kind: "function" },
        { label: "ceil", type: "ceil(", kind: "function" },
        { label: "round", type: "round(", kind: "function" },
        { label: "trunc", type: "trunc(", kind: "function" },
        { label: "abs", type: "abs(", kind: "function" },
        { label: "min", type: "min(", kind: "function" },
        { label: "max", type: "max(", kind: "function" },
        { label: "π", type: "pi", kind: "function" },
        { label: "inf", type: "inf", kind: "function" },
        { label: "nan", type: "nan", kind: "function" },
        { label: "mod", hint: "%", type: " % ", kind: "operator" }
    ]
    readonly property var body: [
        { label: "A", type: "A", digit: 10 },
        { label: "B", type: "B", digit: 11 },
        { label: "7", type: "7", digit: 7 },
        { label: "8", type: "8", digit: 8 },
        { label: "9", type: "9", digit: 9 },
        { label: "÷", type: " / ", kind: "operator" },
        { label: "C", type: "C", digit: 12 },
        { label: "D", type: "D", digit: 13 },
        { label: "4", type: "4", digit: 4 },
        { label: "5", type: "5", digit: 5 },
        { label: "6", type: "6", digit: 6 },
        { label: "×", type: " * ", kind: "operator" },
        { label: "E", type: "E", digit: 14 },
        { label: "F", type: "F", digit: 15 },
        { label: "1", type: "1", digit: 1 },
        { label: "2", type: "2", digit: 2 },
        { label: "3", type: "3", digit: 3 },
        { label: "−", type: " - ", kind: "operator" },
        { label: "(", type: "(", kind: "operator" },
        { label: ")", type: ")", kind: "operator" },
        { label: "±", action: "negate", kind: "operator" },
        { label: "0", type: "0", digit: 0 },
        { label: ",", type: ", ", kind: "operator" },
        { label: "+", type: " + ", kind: "operator" }
    ]
    readonly property var integerBottom: [
        { label: "mod", hint: "%", type: " % ", kind: "operator" },
        { label: "ans", action: "ans", kind: "action" },
        { label: "AC", action: "clear", kind: "action" },
        { label: "⌫", action: "backspace", kind: "action" },
        { label: "=", action: "equals", kind: "equals", span: 2 }
    ]
    readonly property var realBottom: [
        { label: ".", type: ".", kind: "digit" },
        { label: "ans", action: "ans", kind: "action" },
        { label: "AC", action: "clear", kind: "action" },
        { label: "⌫", action: "backspace", kind: "action" },
        { label: "=", action: "equals", kind: "equals", span: 2 }
    ]

    columns: 6
    rowSpacing: 4 * theme.textScale
    columnSpacing: 4 * theme.textScale

    Repeater {
        model: (calculator.real ? keypad.realTop : keypad.integerTop)
               .concat(keypad.body)
               .concat(calculator.real ? keypad.realBottom : keypad.integerBottom)

        delegate: KeyButton {
            required property var modelData

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.columnSpan: modelData.span ?? 1
            Layout.preferredWidth: 60 * theme.textScale
            Layout.preferredHeight: 42 * theme.textScale
            Layout.minimumHeight: 32 * theme.textScale
            label: modelData.label
            hint: modelData.hint ?? ""
            kind: modelData.kind ?? "digit"
            // A digit is only available in a base it belongs to.
            available: modelData.digit === undefined || modelData.digit < calculator.radix
            onActivated: modelData.action !== undefined ? keypad.acted(modelData.action)
                                                        : keypad.typed(modelData.type)
        }
    }
}
