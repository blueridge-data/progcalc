#pragma once

#include "parser.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace progcalc
{

// A value kept between evaluations, in a variable or as ans: a bit pattern from integer mode, or a
// double from real mode. Each mode converts the other's values when it reads them.
using Value = std::variant<uint64_t, double>;

using Variables = std::map<std::string, Value, std::less<>>;

struct Context
{
    // The integer word. In real mode it only says how integer variables and ans are read.
    int bits = 32;
    bool isSigned = false;
    int radix = 10;
    // Evaluate in doubles instead of in the integer word.
    bool real = false;
    // In real mode, 32 to work in floats: each step's result is rounded to the nearest float.
    // Done in a double and rounded once, +, -, *, / and sqrt give what float arithmetic gives, as
    // a double has more than twice a float's precision.
    int realBits = 64;
    Variables variables;
    Value ans = uint64_t{0};
    // The pinned bits; in real mode, those of a double, or a float's with realBits 32.
    std::optional<uint64_t> pin;
};

struct Flags
{
    // An operation's exact result didn't fit the word.
    bool overflow = false;
    // A literal had bits above the word, which were dropped, or a real lost its fraction.
    bool truncated = false;
};

struct Evaluation
{
    std::optional<std::string> assignedName;
    // In integer mode, the bits masked to the word (read them with AsSigned in signed mode); in
    // real mode, a double.
    Value value = uint64_t{0};
    Flags flags;
};

Evaluation Evaluate(std::string_view text, const Context &context);

// A value as integer mode reads it, masked to the word. A real is truncated toward zero, as C
// converts it, and NaN and the infinities become 0; a lost fraction raises flags->truncated.
uint64_t ToInteger(const Value &value, int bits, Flags *flags = nullptr);

// A value as real mode reads it. An integer is masked to the word and read as signed or unsigned.
double ToReal(const Value &value, int bits, bool isSigned);

} // namespace progcalc
