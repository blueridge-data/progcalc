#include "tokenizer.h"

#include "error.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cmath>
#include <limits>

namespace progcalc
{
namespace
{

constexpr std::array<std::string_view, 9> TWO_CHAR_OPERATORS = {"<<", ">>", "<=", ">=", "==", "!=", "&&", "||", "**"};
constexpr std::string_view ONE_CHAR_OPERATORS = "+-*/%&|^~!(),=<>";

bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

bool IsHexDigit(char c)
{
    return std::isxdigit(static_cast<unsigned char>(c)) != 0;
}

bool IsWordChar(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

std::string RadixName(int radix)
{
    switch (radix)
    {
    case 16:
        return "HEX";
    case 8:
        return "OCT";
    case 2:
        return "BIN";
    default:
        return "DEC";
    }
}

std::string ToLower(std::string_view text)
{
    std::string lower(text);
    for (char &c : lower)
    {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return lower;
}

// Length of the float literal starting at pos, or 0 if there is none there: digits '.' digits,
// with digits on at least one side, then an optional exponent and "f". In DEC, as in C, digits
// with an exponent and no point are a float too ("1e3"), where progcalc.el wants the point. In
// HEX "e" is a digit, and in OCT and BIN it was never part of a number, so only DEC reads it.
size_t FloatLiteralLength(std::string_view text, size_t pos, int radix)
{
    size_t end = pos;
    while (end < text.size() && IsDigit(text[end]))
    {
        ++end;
    }
    const bool digitsBefore = end > pos;
    const bool exponentOnly =
        radix == 10 && digitsBefore && end < text.size() && (text[end] == 'e' || text[end] == 'E');
    if (!exponentOnly)
    {
        if (end >= text.size() || text[end] != '.')
        {
            return 0;
        }
        ++end;
        const size_t fractionStart = end;
        while (end < text.size() && IsDigit(text[end]))
        {
            ++end;
        }
        if (!digitsBefore && end == fractionStart)
        {
            return 0;
        }
    }
    const size_t mantissaEnd = end;

    // The exponent only counts when it has digits; "1.e" is "1." followed by the name "e".
    if (end < text.size() && (text[end] == 'e' || text[end] == 'E'))
    {
        size_t exponent = end + 1;
        if (exponent < text.size() && (text[exponent] == '+' || text[exponent] == '-'))
        {
            ++exponent;
        }
        const size_t exponentDigits = exponent;
        while (exponent < text.size() && IsDigit(text[exponent]))
        {
            ++exponent;
        }
        if (exponent > exponentDigits)
        {
            end = exponent;
        }
    }
    // Without a point, only the exponent makes it a float: "1e" is 1 and then the name "e".
    if (exponentOnly && end == mantissaEnd)
    {
        return 0;
    }

    if (end < text.size() && (text[end] == 'f' || text[end] == 'F'))
    {
        ++end;
    }
    return end - pos;
}

// Whether a decimal literal too far out of range for a float is too large rather than too small:
// the power of ten of its first significant digit, counting the exponent, is not negative.
bool TooLarge(std::string_view number)
{
    const size_t e = number.find_first_of("eE");
    const std::string_view mantissa = number.substr(0, e);
    const size_t firstDigit = mantissa.find_first_of("123456789");
    if (firstDigit == std::string_view::npos)
    {
        return false;
    }
    const size_t point = std::min(mantissa.find('.'), mantissa.size());
    long power =
        firstDigit < point ? static_cast<long>(point - firstDigit) - 1 : -static_cast<long>(firstDigit - point);

    if (e != std::string_view::npos)
    {
        std::string_view digits = number.substr(e + 1);
        const bool negative = !digits.empty() && digits.front() == '-';
        if (!digits.empty() && (digits.front() == '-' || digits.front() == '+'))
        {
            digits.remove_prefix(1);
        }
        // An exponent too long for a long is far past either end of the range anyway.
        long exponent = 0;
        if (std::from_chars(digits.data(), digits.data() + digits.size(), exponent).ec != std::errc())
        {
            exponent = 1'000'000;
        }
        power += negative ? -exponent : exponent;
    }
    return power >= 0;
}

// Reads a decimal number into a double or float. Past the type's range it is infinite, or zero
// when it is too small, as Emacs reads it; from_chars would leave the value untouched instead.
template <typename T> T ReadDecimal(std::string_view number)
{
    T value{};
    if (std::from_chars(number.data(), number.data() + number.size(), value).ec == std::errc::result_out_of_range)
    {
        value = TooLarge(number) ? std::numeric_limits<T>::infinity() : T{0};
    }
    return value;
}

Token IntegerToken(std::string_view text, int radix);

// Reads digits and an exponent with no point ("1e3", "1000e-3") as the whole number they name,
// for integer mode: the same low bits and "too wide" flag as typing its digits would give. One
// that isn't whole ("2e-5") is marked so, to be an error there.
void ReadWholeNumber(std::string_view number, Token &token)
{
    token.integerForm = true;
    const size_t e = number.find_first_of("eE");
    std::string digits(number.substr(0, e));
    std::string_view exponentText = number.substr(e + 1);
    const bool negative = exponentText.front() == '-';
    if (exponentText.front() == '-' || exponentText.front() == '+')
    {
        exponentText.remove_prefix(1);
    }
    // An exponent too long for a long is past any word anyway.
    long exponent = 0;
    if (std::from_chars(exponentText.data(), exponentText.data() + exponentText.size(), exponent).ec != std::errc())
    {
        exponent = 1'000'000;
    }

    const size_t significant = digits.find_first_not_of('0');
    if (significant == std::string::npos)
    {
        token.whole = true;
        return;
    }
    if (negative)
    {
        // Whole only if the exponent takes away nothing but zeros.
        const size_t zeros = digits.size() - 1 - digits.find_last_not_of('0');
        if (static_cast<unsigned long>(exponent) > zeros)
        {
            return;
        }
        digits.erase(digits.size() - static_cast<size_t>(exponent));
    }
    else if (exponent >= 64)
    {
        // A multiple of 10^64, so of 2^64: no low bits are left, and it is far too wide.
        token.whole = true;
        token.exceeds64Bits = true;
        return;
    }
    else
    {
        digits.append(static_cast<size_t>(exponent), '0');
    }
    const Token integer = IntegerToken(digits, 10);
    token.whole = true;
    token.integer = integer.integer;
    token.exceeds64Bits = integer.exceeds64Bits;
}

Token FloatToken(std::string_view text)
{
    Token token{TokenKind::Float, std::string(text)};
    token.single = text.back() == 'f' || text.back() == 'F';
    const std::string_view number = token.single ? text.substr(0, text.size() - 1) : text;

    // from_chars ignores the locale, unlike strtod, which Qt's setlocale call would make read
    // "1.5" as 1 in a locale that writes decimal commas. A single-precision literal is read
    // straight into a float, so it is rounded once rather than through a double.
    token.doubleValue = ReadDecimal<double>(number);
    if (token.single)
    {
        token.singleValue = ReadDecimal<float>(number);
    }
    else if (number.find('.') == std::string_view::npos)
    {
        ReadWholeNumber(number, token);
    }
    return token;
}

int DigitValue(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'z')
    {
        return 10 + (c - 'a');
    }
    return -1;
}

// The exact value of the digits (lowercase, no prefix, already checked) rounded to the nearest
// double, however many digits there are.
double RealValue(const std::string &digits, int radix)
{
    if (radix == 10)
    {
        // from_chars rounds correctly whatever the length, and ignores the locale.
        double value = 0.0;
        std::from_chars(digits.data(), digits.data() + digits.size(), value);
        return value;
    }

    // A power-of-two base: keep the first 64 significant bits and how many bits follow them.
    // Any set bit among those that follow goes into bit 0, eleven places below where the
    // conversion to 53 bits rounds, so a value just past a halfway point rounds up as it should.
    const int bitsPerDigit = radix == 16 ? 4 : radix == 8 ? 3 : 1;
    uint64_t leading = 0;
    int leadingBits = 0;
    int droppedBits = 0;
    bool droppedOnes = false;
    for (char c : digits)
    {
        const int digit = DigitValue(c);
        for (int bit = bitsPerDigit - 1; bit >= 0; --bit)
        {
            const bool one = ((digit >> bit) & 1) != 0;
            if (leadingBits == 0 && !one)
            {
                continue;
            }
            if (leadingBits < 64)
            {
                leading = (leading << 1) | (one ? 1 : 0);
                ++leadingBits;
            }
            else
            {
                ++droppedBits;
                droppedOnes = droppedOnes || one;
            }
        }
    }
    return std::ldexp(static_cast<double>(leading | (droppedOnes ? 1 : 0)), droppedBits);
}

Token IntegerToken(std::string_view text, int radix)
{
    std::string clean;
    for (char c : ToLower(text))
    {
        if (c != '_')
        {
            clean += c;
        }
    }

    // 0x, 0o and 0b win over the input base.
    if (clean.size() >= 2 && clean[0] == '0' && (clean[1] == 'x' || clean[1] == 'o' || clean[1] == 'b'))
    {
        radix = clean[1] == 'x' ? 16 : clean[1] == 'o' ? 8 : 2;
        clean.erase(0, 2);
    }

    // C suffixes such as u, ul, ull and z are dropped, when they follow a digit.
    size_t suffix = clean.size();
    while (suffix > 0 && (clean[suffix - 1] == 'u' || clean[suffix - 1] == 'l' || clean[suffix - 1] == 'z'))
    {
        --suffix;
    }
    if (suffix < clean.size() && suffix > 0 && DigitValue(clean[suffix - 1]) >= 0 && DigitValue(clean[suffix - 1]) < 16)
    {
        clean.erase(suffix);
    }

    if (clean.empty())
    {
        throw Error("Incomplete number '" + std::string(text) + "'");
    }

    Token token{TokenKind::Integer, std::string(text)};
    const uint64_t base = static_cast<uint64_t>(radix);
    for (char c : clean)
    {
        const int digit = DigitValue(c);
        if (digit < 0 || digit >= radix)
        {
            const char shown = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            throw Error("'" + std::string(1, shown) + "' is not a " + RadixName(radix) + " digit");
        }
        // Unsigned arithmetic wraps, which keeps exactly the low 64 bits; the overflow check
        // records that higher bits were lost.
        uint64_t next;
        if (__builtin_mul_overflow(token.integer, base, &next) ||
            __builtin_add_overflow(next, static_cast<uint64_t>(digit), &next))
        {
            token.exceeds64Bits = true;
        }
        token.integer = token.integer * base + static_cast<uint64_t>(digit);
    }
    token.realValue = RealValue(clean, radix);
    return token;
}

bool FollowedByCall(std::string_view text, size_t end)
{
    while (end < text.size() && (text[end] == ' ' || text[end] == '\t'))
    {
        ++end;
    }
    return end < text.size() && text[end] == '(';
}

bool AllHexDigits(std::string_view word)
{
    for (char c : word)
    {
        if (!IsHexDigit(c) && c != '_')
        {
            return false;
        }
    }
    return true;
}

} // namespace

std::vector<Token> Tokenize(std::string_view text, int radix)
{
    std::vector<Token> tokens;
    size_t pos = 0;

    while (pos < text.size())
    {
        const char c = text[pos];
        const std::string_view two = text.substr(pos, 2);

        if (c == ' ' || c == '\t' || c == '\n')
        {
            ++pos;
            continue;
        }

        bool isTwoCharOperator = false;
        for (std::string_view op : TWO_CHAR_OPERATORS)
        {
            isTwoCharOperator = isTwoCharOperator || two == op;
        }
        if (isTwoCharOperator)
        {
            tokens.push_back(Token{TokenKind::Operator, std::string(two)});
            pos += 2;
            continue;
        }

        if (const size_t length = FloatLiteralLength(text, pos, radix); length > 0)
        {
            tokens.push_back(FloatToken(text.substr(pos, length)));
            pos += length;
            continue;
        }

        if (ONE_CHAR_OPERATORS.find(c) != std::string_view::npos)
        {
            tokens.push_back(Token{TokenKind::Operator, std::string(1, c)});
            ++pos;
            continue;
        }

        if (IsWordChar(c))
        {
            size_t end = pos;
            while (end < text.size() && IsWordChar(text[end]))
            {
                ++end;
            }
            const std::string_view word = text.substr(pos, end - pos);

            // A word is a number if it starts with a digit, or in HEX mode if it is all hex
            // digits and isn't a function call. Otherwise it is a name.
            const bool isNumber =
                IsDigit(word[0]) || (radix == 16 && word[0] != '_' && AllHexDigits(word) && !FollowedByCall(text, end));
            tokens.push_back(isNumber ? IntegerToken(word, radix) : Token{TokenKind::Name, std::string(word)});
            pos = end;
            continue;
        }

        throw Error("Unexpected '" + std::string(1, c) + "'");
    }

    return tokens;
}

} // namespace progcalc
