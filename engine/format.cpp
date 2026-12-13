#include "format.h"

#include "error.h"
#include "tokenizer.h"
#include "word.h"

#include <vector>

namespace progcalc
{
namespace
{

std::string Digits(uint64_t value, int radix)
{
    if (value == 0)
    {
        return "0";
    }
    std::string digits;
    while (value != 0)
    {
        digits.insert(digits.begin(), "0123456789ABCDEF"[value % static_cast<uint64_t>(radix)]);
        value /= static_cast<uint64_t>(radix);
    }
    return digits;
}

// Inserts the separator every size characters, counting from the right.
std::string Group(const std::string &text, size_t size, const std::string &separator)
{
    std::string grouped;
    size_t remaining = text.size();
    for (char c : text)
    {
        grouped += c;
        --remaining;
        if (remaining > 0 && remaining % size == 0)
        {
            grouped += separator;
        }
    }
    return grouped;
}

std::string PadLeft(const std::string &text, size_t width)
{
    return text.size() >= width ? text : std::string(width - text.size(), '0') + text;
}

std::string SignedDecimal(uint64_t value, int bits)
{
    const int64_t signedValue = AsSigned(value, bits);
    if (signedValue >= 0)
    {
        return Digits(value, 10);
    }
    // The magnitude in unsigned arithmetic, so INT64_MIN negates without overflow.
    return "-" + Digits(uint64_t{0} - static_cast<uint64_t>(signedValue), 10);
}

} // namespace

std::string HexPanel(uint64_t value, int bits)
{
    return "0x" + Group(PadLeft(Digits(value, 16), static_cast<size_t>(bits / 4)), 4, "_");
}

std::string DecPanel(uint64_t value, int bits, bool isSigned)
{
    const std::string decimal = isSigned ? SignedDecimal(value, bits) : Digits(value, 10);
    if (decimal[0] == '-')
    {
        return "-" + Group(decimal.substr(1), 3, ",");
    }
    return Group(decimal, 3, ",");
}

std::string DecUnsignedNote(uint64_t value, int bits, bool isSigned)
{
    if (!isSigned || AsSigned(value, bits) >= 0)
    {
        return "";
    }
    return "unsigned " + Group(Digits(value, 10), 3, ",");
}

std::string OctPanel(uint64_t value)
{
    return "0o" + Group(Digits(value, 8), 3, "_");
}

std::string BinPanel(uint64_t value)
{
    // Leading zero nibbles are trimmed; a later bit grid shows the full word.
    const std::string digits = Digits(value, 2);
    return Group(PadLeft(digits, (digits.size() + 3) / 4 * 4), 4, " ");
}

std::string CopyForm(uint64_t value, int radix, int bits, bool isSigned)
{
    switch (radix)
    {
    case 16:
        return "0x" + Digits(value, 16);
    case 8:
        return "0o" + Digits(value, 8);
    case 2:
        return "0b" + Digits(value, 2);
    default:
        return EntryForm(value, radix, bits, isSigned);
    }
}

std::string EntryForm(uint64_t value, int radix, int bits, bool isSigned)
{
    if (radix == 10 && isSigned)
    {
        return SignedDecimal(value, bits);
    }
    return Digits(value, radix);
}

} // namespace progcalc

namespace progcalc
{

std::optional<std::string> ConvertEntry(std::string_view entry, int from, int to)
{
    std::vector<Token> tokens;
    try
    {
        tokens = Tokenize(entry, from);
    }
    catch (const Error &)
    {
        return std::nullopt;
    }

    // What came before each token: its kind, with operators read as unary marked apart.
    enum class Previous
    {
        None,
        Integer,
        Float,
        Name,
        Operator,
        Unary,
    };

    std::string out;
    Previous previous = Previous::None;
    std::string previousText;
    for (const Token &token : tokens)
    {
        if (token.kind == TokenKind::Integer && token.exceeds64Bits)
        {
            return std::nullopt;
        }
        const std::string text = token.kind == TokenKind::Integer ? Digits(token.integer, to) : token.text;

        const bool isUnary = (text == "-" || text == "+" || text == "~" || text == "!") &&
                             (previous == Previous::None || (previous == Previous::Operator && previousText != ")"));
        const bool tight = previous == Previous::None || previous == Previous::Unary || previousText == "(" ||
                           text == ")" || text == "," || (text == "(" && previous == Previous::Name);

        out += (tight ? "" : " ") + text;

        switch (token.kind)
        {
        case TokenKind::Integer:
            previous = Previous::Integer;
            break;
        case TokenKind::Float:
            previous = Previous::Float;
            break;
        case TokenKind::Name:
            previous = Previous::Name;
            break;
        case TokenKind::Operator:
            previous = isUnary ? Previous::Unary : Previous::Operator;
            break;
        }
        previousText = text;
    }
    return out;
}

} // namespace progcalc
