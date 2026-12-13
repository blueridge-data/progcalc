#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace progcalc
{

// How a field's value is shown, besides as a number: written after the field as "as VIEW".
struct View
{
    enum class Kind
    {
        // Only the number.
        None,
        // Dotted quad, of 32 bits.
        Ip4,
        // Six bytes in hex, of 48 bits.
        Mac,
        // Seconds or milliseconds since 1970, in UTC.
        Time,
        TimeMs,
        // Two's complement at the field's own width.
        Signed,
        // ASCII, a byte at a time, the highest first.
        Char,
        // Names for values: {0 idle, 1 rx, 2 tx}.
        Names,
        // An expression of x, the field's value, and the other fields by name, read as a real:
        // (x * 0.0625 - 40), with a unit after it if quoted: "°C".
        Expression,
    };

    Kind kind = Kind::None;
    std::string expression{};
    std::string unit{};
    std::vector<std::pair<uint64_t, std::string>> names{};
};

// A named run of bits in a layout, from high down to low inclusive, and how it is shown.
struct Field
{
    std::string name;
    int high = 0;
    int low = 0;
    View view{};
};

struct Layout
{
    std::string name;
    std::string spec;
};

// Reads a layout's fields, written as progcalc.el writes them: NAME[bit] or NAME[hi:lo], separated
// by spaces or commas, as in "EN[0] MODE[3:1]". A field may be followed by "as" and a view:
// ip4, mac, time, time_ms, signed or char; names, as {0 idle, 1 rx}; or an expression in
// parentheses, with an optional unit in quotes: (x * 0.0625 - 40) "°C".
//
// Unlike progcalc.el, which skipped what it couldn't read, anything else is an Error, as are a bit
// past 63, fields that overlap, two fields with one name, and a view the field's width can't
// have (ip4 needs 32 bits), so that a typo shows rather than silently losing a field.
std::vector<Field> ParseLayout(std::string_view spec);

// What a field's view makes of its value: the text, and for a time, the same time where the
// computer is. values has every field of the layout by name, for an expression to use. Throws
// Error when an expression can't be worked out.
struct ViewText
{
    std::string text;
    std::string local;
};
ViewText FormatView(const Field &field, uint64_t value, const std::map<std::string, uint64_t, std::less<>> &values);

// A value typed as a field's view shows it: "10.0.0.1" for ip4, "2026-12-13 14:05" for time, a
// name for names. Empty if the text isn't in that form, to be read as an expression instead.
std::optional<uint64_t> ParseViewValue(const Field &field, std::string_view text);

// The layouts that come with progcalc, each of whose specs ParseLayout reads.
const std::vector<Layout> &BuiltInLayouts();

} // namespace progcalc
