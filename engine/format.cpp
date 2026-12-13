#include "format.h"

#include "error.h"
#include "ieee754.h"
#include "tokenizer.h"
#include "word.h"

#include <algorithm>
#include <cfloat>
#include <charconv>
#include <cmath>
#include <cstring>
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

        // A sign after another sign is unary too, where progcalc.el reads it as binary and writes
        // "- -5" as "-- 5".
        const bool isUnary = (text == "-" || text == "+" || text == "~" || text == "!") &&
                             (previous == Previous::None || previous == Previous::Unary ||
                              (previous == Previous::Operator && previousText != ")"));
        // Two of the same sign keep a space between them, so "- -5" doesn't read as C's "--".
        const bool doubledSign = previous == Previous::Unary && previousText == text && (text == "-" || text == "+");
        const bool tight =
            !doubledSign && (previous == Previous::None || previous == Previous::Unary || previousText == "(" ||
                             text == ")" || text == "," || (text == "(" && previous == Previous::Name));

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

namespace progcalc
{

std::string FormatDouble(double value, int bits)
{
    if (std::isnan(value))
    {
        return "NaN";
    }
    if (std::isinf(value))
    {
        return value > 0 ? "+Inf" : "-Inf";
    }

    // Emacs starts at 15 digits, the most a double always keeps; below the smallest normal
    // double (zero and subnormals) it starts at one. to_chars ignores the locale, unlike printf. A
    // float starts at 6, the most it always keeps, and needs at most 9.
    const bool single = bits == 32;
    const int fewest = single ? (std::fabs(value) < FLT_MIN ? 1 : FLT_DIG) : (std::fabs(value) < DBL_MIN ? 1 : DBL_DIG);
    const int most = single ? 9 : 17;
    char buffer[64];
    std::string text;
    for (int precision = fewest; precision <= most; ++precision)
    {
        const auto result = std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::general, precision);
        text.assign(buffer, result.ptr);
        double readBack = 0.0;
        std::from_chars(text.data(), text.data() + text.size(), readBack);
        if (single ? static_cast<float>(readBack) == static_cast<float>(value) : readBack == value)
        {
            break;
        }
    }
    // Fewer digits than a double's 15 would write a float's whole numbers with an exponent
    // (1044480 as 1.04448e+06): written out instead, as a double's are, up to the 15 digits where a
    // double's turn to an exponent too.
    if (single && text.find('e') != std::string::npos && std::fabs(value) >= 1.0 && std::fabs(value) < 1e15)
    {
        const int digits = static_cast<int>(std::floor(std::log10(std::fabs(value)))) + 1;
        const int precision = std::max(digits, static_cast<int>(text.find('e') - (text[0] == '-' ? 2 : 1)));
        const auto result = std::to_chars(buffer, buffer + sizeof buffer, value, std::chars_format::general, precision);
        text.assign(buffer, result.ptr);
    }

    if (text.find_first_of(".e") == std::string::npos)
    {
        text += ".0";
    }
    return text;
}

std::string RealEntryForm(double value, int bits)
{
    if (std::isnan(value))
    {
        return "nan";
    }
    if (std::isinf(value))
    {
        return value > 0 ? "inf" : "-inf";
    }
    // "1e+20" has no point, so it would read back as an integer.
    std::string text = FormatDouble(value, bits);
    if (text.find('.') == std::string::npos)
    {
        text.replace(text.find('e'), 1, ".0e");
    }
    return text;
}

uint64_t DoubleDisplayBits(double value)
{
    const uint64_t bits = DoubleBits(value);
    if (std::isnan(value))
    {
        return (bits & 0x8000000000000000) | 0x7FF8000000000000;
    }
    return bits;
}

double DoubleOf(uint64_t bits)
{
    double value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

uint64_t RealDisplayBits(double value, int bits)
{
    if (bits != 32)
    {
        return DoubleDisplayBits(value);
    }
    const uint32_t pattern = SingleBits(static_cast<float>(value));
    if (std::isnan(value))
    {
        return (pattern & 0x80000000) | 0x7FC00000;
    }
    return pattern;
}

double RealOf(uint64_t pattern, int bits)
{
    if (bits != 32)
    {
        return DoubleOf(pattern);
    }
    const auto low = static_cast<uint32_t>(pattern);
    float value;
    std::memcpy(&value, &low, sizeof value);
    return value;
}

std::string RealFields(uint64_t pattern, int bits)
{
    if (bits != 32)
    {
        return DoubleFields(pattern);
    }
    constexpr int MANTISSA_BITS = 23;
    constexpr int EXPONENT_MAX = 0xFF;
    constexpr int BIAS = 127;

    const int sign = static_cast<int>((pattern >> 31) & 1);
    const int exponent = static_cast<int>((pattern >> MANTISSA_BITS) & EXPONENT_MAX);
    const uint64_t mantissa = pattern & ((uint64_t{1} << MANTISSA_BITS) - 1);
    std::string exponentText;
    if (exponent == EXPONENT_MAX)
    {
        exponentText = mantissa == 0 ? "inf" : "nan";
    }
    else if (exponent == 0)
    {
        exponentText = mantissa == 0 ? "zero" : "subnormal";
    }
    else
    {
        const int unbiased = exponent - BIAS;
        exponentText = (unbiased >= 0 ? "+" : "") + std::to_string(unbiased);
    }
    return "sign " + std::to_string(sign) + "  exp " + exponentText + "  mant 0x" + Digits(mantissa, 16);
}

std::string DoubleFields(uint64_t bits)
{
    constexpr int MANTISSA_BITS = 52;
    constexpr int EXPONENT_MAX = 0x7FF;
    constexpr int BIAS = 1023;

    const int sign = static_cast<int>(bits >> 63);
    const int exponent = static_cast<int>((bits >> MANTISSA_BITS) & EXPONENT_MAX);
    const uint64_t mantissa = bits & ((uint64_t{1} << MANTISSA_BITS) - 1);

    std::string exponentText;
    if (exponent == EXPONENT_MAX)
    {
        exponentText = mantissa == 0 ? "inf" : "nan";
    }
    else if (exponent == 0)
    {
        exponentText = mantissa == 0 ? "zero" : "subnormal";
    }
    else
    {
        const int unbiased = exponent - BIAS;
        exponentText = (unbiased >= 0 ? "+" : "") + std::to_string(unbiased);
    }
    return "sign " + std::to_string(sign) + "  exp " + exponentText + "  mant 0x" + Digits(mantissa, 16);
}

} // namespace progcalc
