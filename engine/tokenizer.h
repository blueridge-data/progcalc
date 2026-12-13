#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace progcalc
{

enum class TokenKind
{
    Integer,
    Float,
    Name,
    Operator,
};

struct Token
{
    TokenKind kind;
    // As typed, for error messages; for an operator, the operator itself.
    std::string text{};
    // Integer: the low 64 bits, and whether the literal had more than that.
    uint64_t integer = 0;
    bool exceeds64Bits = false;
    // The literal's exact value rounded to a double, for real mode, however wide it is.
    double realValue = 0.0;
    // Float: the literal read as a double, and directly as a float for an "f" suffix.
    double doubleValue = 0.0;
    float singleValue = 0.0f;
    bool single = false;
    // Float written with an exponent and no point or "f" ("1e3"): integer mode reads it as the
    // whole number it names, in integer and exceeds64Bits, if it is one.
    bool integerForm = false;
    bool whole = false;
};

std::vector<Token> Tokenize(std::string_view text, int radix);

} // namespace progcalc
