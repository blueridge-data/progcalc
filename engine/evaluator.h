#pragma once

#include "parser.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace progcalc
{

using Variables = std::map<std::string, uint64_t, std::less<>>;

struct Context
{
    int bits = 32;
    bool isSigned = false;
    int radix = 10;
    Variables variables;
    uint64_t ans = 0;
    std::optional<uint64_t> pin;
};

struct Flags
{
    // An operation's exact result didn't fit the word.
    bool overflow = false;
    // A literal had bits above the word, which were dropped.
    bool truncated = false;
};

struct Evaluation
{
    std::optional<std::string> assignedName;
    // Masked to the word; read it with AsSigned in signed mode.
    uint64_t value = 0;
    Flags flags;
};

Evaluation Evaluate(std::string_view text, const Context &context);

} // namespace progcalc
