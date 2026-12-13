import QtQuick
import QtQuick.Layouts

// The operations, two to a row beside the history: what a programmer's calculator is for, and what the keyboard
// either has no key for or doesn't name. Digits, arithmetic and editing are left to the keyboard.
// In real mode the bitwise ones give way to the real functions. Hovering a key says what it does
// and how to type it, so the keys also teach the syntax.
//
// An operator is typed at the cursor. A function is called on what there is: the selection, or
// else the whole entry, or else ans; one that takes no value to work on (bit, mask, min, max)
// only wraps a selection. The cursor is left where the next argument goes.
GridLayout {
    id: operations

    // Typed at the cursor: an operator such as " & ", or a constant.
    signal typed(string text)
    // A function to call: its name, how many arguments it takes, and whether the first is the
    // value to work on.
    signal called(string name, int arity, bool wraps)

    readonly property var integerKeys: [
        { label: "AND", hint: "&", type: " & ", tip: "x & y  ·  bitwise and" },
        { label: "OR", hint: "|", type: " | ", tip: "x | y  ·  bitwise or" },
        { label: "XOR", hint: "^", type: " ^ ", tip: "x ^ y  ·  bitwise exclusive or" },
        { label: "NOT", hint: "~", type: "~", tip: "~x  ·  every bit flipped" },
        { label: "<<", hint: "", type: " << ", tip: "x << n  ·  shift left by n bits" },
        { label: ">>", hint: "", type: " >> ", tip: "x >> n  ·  shift right by n bits; arithmetic when signed" },
        { label: "rol", call: "rol", arity: 2, wraps: true, tip: "rol(x, n)  ·  rotate left by n bits" },
        { label: "ror", call: "ror", arity: 2, wraps: true, tip: "ror(x, n)  ·  rotate right by n bits" },
        { label: "pop", call: "popcount", arity: 1, wraps: true, tip: "popcount(x)  ·  how many bits are set" },
        { label: "clz", call: "clz", arity: 1, wraps: true, tip: "clz(x)  ·  leading zeros, above the highest set bit" },
        { label: "ctz", call: "ctz", arity: 1, wraps: true, tip: "ctz(x)  ·  trailing zeros, below the lowest set bit" },
        { label: "bswap", call: "bswap", arity: 1, wraps: true, tip: "bswap(x)  ·  the bytes in reverse order" },
        { label: "bit", call: "bit", arity: 1, wraps: false, tip: "bit(n)  ·  only bit n set: 1 << n" },
        { label: "mask", call: "mask", arity: 2, wraps: false, tip: "mask(hi, lo)  ·  bits hi down to lo set" },
        { label: "field", call: "field", arity: 3, wraps: true, tip: "field(x, hi, lo)  ·  bits hi down to lo of x, shifted down" },
        { label: "sext", call: "sext", arity: 2, wraps: true, tip: "sext(x, n)  ·  the low n bits of x, sign-extended" }
    ]
    readonly property var realKeys: [
        { label: "floor", call: "floor", arity: 1, wraps: true, tip: "floor(x)  ·  rounded down" },
        { label: "ceil", call: "ceil", arity: 1, wraps: true, tip: "ceil(x)  ·  rounded up" },
        { label: "round", call: "round", arity: 1, wraps: true, tip: "round(x)  ·  to the nearest, halves away from 0" },
        { label: "trunc", call: "trunc", arity: 1, wraps: true, tip: "trunc(x)  ·  rounded toward 0" },
        { label: "abs", call: "abs", arity: 1, wraps: true, tip: "abs(x)  ·  without its sign" },
        { label: "sqrt", call: "sqrt", arity: 1, wraps: true, tip: "sqrt(x)  ·  square root" },
        { label: "min", call: "min", arity: 2, wraps: false, tip: "min(a, b, …)  ·  the smallest" },
        { label: "max", call: "max", arity: 2, wraps: false, tip: "max(a, b, …)  ·  the largest" },
        { label: "mod", hint: "%", type: " % ", tip: "x % y  ·  remainder, with the sign of x" },
        { label: "π", hint: "pi", type: "pi", tip: "pi" },
        { label: "inf", hint: "", type: "inf", tip: "inf  ·  infinity" },
        { label: "nan", hint: "", type: "nan", tip: "nan  ·  not a number" }
    ]

    // The least height the keys fit in, at their smallest.
    readonly property real smallestHeight: {
        const rows = Math.ceil((calculator.real ? realKeys : integerKeys).length / columns);
        return rows * smallestKey + (rows - 1) * rowSpacing;
    }
    readonly property real smallestKey: 28 * theme.textScale

    columns: 2
    rowSpacing: 4 * theme.textScale
    columnSpacing: 4 * theme.textScale

    Repeater {
        model: calculator.real ? operations.realKeys : operations.integerKeys

        delegate: KeyButton {
            required property var modelData

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredWidth: 84 * theme.textScale
            Layout.preferredHeight: 46 * theme.textScale
            // They share the column's height with the history's, down to this.
            Layout.minimumHeight: operations.smallestKey
            Layout.maximumHeight: 52 * theme.textScale
            label: modelData.label
            hint: modelData.hint ?? ""
            kind: modelData.call !== undefined ? "function" : "operator"
            tip: modelData.tip + "  ·  type " + (modelData.call !== undefined ? modelData.call + "("
                                                                              : modelData.type.trim())
            onActivated: modelData.call !== undefined
                         ? operations.called(modelData.call, modelData.arity, modelData.wraps)
                         : operations.typed(modelData.type)
        }
    }
}
