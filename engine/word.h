#pragma once

#include <cstdint>

namespace progcalc
{

// The word sizes the calculator works in, in bits.
constexpr int WORD_SIZES[] = {8, 16, 32, 64};

uint64_t MaskToWidth(uint64_t value, int bits);
int64_t AsSigned(uint64_t value, int bits);

} // namespace progcalc
