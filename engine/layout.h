#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace progcalc
{

// A named run of bits in a layout, from high down to low inclusive.
struct Field
{
    std::string name;
    int high = 0;
    int low = 0;
};

struct Layout
{
    std::string name;
    std::string spec;
};

// Reads a layout's fields, written as progcalc.el writes them: NAME[bit] or NAME[hi:lo], separated
// by spaces or commas, as in "EN[0] MODE[3:1]". Unlike progcalc.el, which skipped what it couldn't
// read, anything else is an Error, as are a bit past 63, fields that overlap, and two fields with
// one name, so that a typo shows rather than silently losing a field.
std::vector<Field> ParseLayout(std::string_view spec);

// The layouts that come with progcalc, each of whose specs ParseLayout reads.
const std::vector<Layout> &BuiltInLayouts();

} // namespace progcalc
