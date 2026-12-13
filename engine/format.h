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

// The entry rewritten with its numbers in base to instead of from, spaced the way the Emacs
// progcalc spaces it. Nothing if the entry has a character that can't be read, or a number too
// wide to rewrite.
std::optional<std::string> ConvertEntry(std::string_view entry, int from, int to);

} // namespace progcalc
