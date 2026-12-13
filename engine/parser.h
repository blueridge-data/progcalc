#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace progcalc
{

enum class NodeKind
{
    Integer,
    Float,
    Variable,
    Call,
    Unary,
    Binary,
};

struct Node
{
    NodeKind kind;
    // Variable or function name, or the operator.
    std::string name{};
    std::vector<Node> children{};

    uint64_t integer = 0;
    bool exceeds64Bits = false;
    // The literal's exact value rounded to a double, for real mode, however wide it is.
    double realValue = 0.0;

    double doubleValue = 0.0;
    float singleValue = 0.0f;
    bool single = false;
    // As Token has them: a float like "1e3" that integer mode reads as a whole number.
    bool integerForm = false;
    bool whole = false;
};

struct ParsedInput
{
    // The variable assigned with "name = ...", if any.
    std::optional<std::string> assignedName;
    Node tree;
};

ParsedInput Parse(std::string_view text, int radix);

} // namespace progcalc
