#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace progcalc
{

// The lines of the base panel, as the Emacs progcalc writes them.
std::string HexPanel(uint64_t value, int bits);
std::string DecPanel(uint64_t value, int bits, bool isSigned);
// In signed mode, a negative value's unsigned reading, shown next to the decimal line; otherwise empty.
std::string DecUnsignedNote(uint64_t value, int bits, bool isSigned);
std::string OctPanel(uint64_t value);
std::string BinPanel(uint64_t value);

// The value in the input base with a C-style prefix, as copied: 0xFF, 0o17, 0b101, or decimal.
std::string CopyForm(uint64_t value, int radix, int bits, bool isSigned);
// The value as it would be typed in the input base: no prefix, no grouping.
std::string EntryForm(uint64_t value, int radix, int bits, bool isSigned);

// A double as Emacs prints it: the shortest of 15, 16 or 17 significant digits that reads back as
// the same double, with ".0" added when there is no point or exponent (100.0, 1e+20); NaN, +Inf
// and -Inf otherwise. With bits 32, the value is a float's, and the digits are the fewest, from 6
// to 9, that read back as the same float: 0.1, not 0.10000000149011612.
std::string FormatDouble(double value, int bits = 64);
// A double as it would be typed in real mode: 1.0e+20 rather than 1e+20, nan, inf and -inf.
std::string RealEntryForm(double value, int bits = 64);

// The bits real mode shows for a double: its IEEE-754 pattern, with any NaN made the quiet NaN
// of the same sign, as the Emacs version encodes it.
uint64_t DoubleDisplayBits(double value);
double DoubleOf(uint64_t bits);

// As those, for a real of bits 32 (a float, rounded to the nearest) or 64 (a double).
uint64_t RealDisplayBits(double value, int bits);
double RealOf(uint64_t pattern, int bits);

// The fields of a double's bits, for the F64 line: "sign 0  exp +3  mant 0x4000000000000".
std::string DoubleFields(uint64_t bits);
// As that, for a float's bits too.
std::string RealFields(uint64_t pattern, int bits);

// The entry rewritten with its numbers in base to instead of from, spaced the way the Emacs
// progcalc spaces it. Nothing if the entry has a character that can't be read, or a number too
// wide to rewrite.
std::optional<std::string> ConvertEntry(std::string_view entry, int from, int to);

} // namespace progcalc
