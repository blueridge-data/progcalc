#include "word.h"

namespace progcalc
{

uint64_t MaskToWidth(uint64_t value, int bits)
{
    // Shifting a 64-bit value by 64 is undefined behaviour in C++, so the full word is its own case.
    if (bits >= 64)
    {
        return value;
    }
    return value & ((uint64_t{1} << bits) - 1);
}

int64_t AsSigned(uint64_t value, int bits)
{
    const uint64_t word = MaskToWidth(value, bits);
    if (bits >= 64)
    {
        return static_cast<int64_t>(word);
    }

    const uint64_t signBit = uint64_t{1} << (bits - 1);
    if ((word & signBit) == 0)
    {
        return static_cast<int64_t>(word);
    }
    // Negative: subtract 2^bits, done in signed arithmetic that cannot overflow for bits < 64.
    return static_cast<int64_t>(word) - (int64_t{1} << bits);
}

} // namespace progcalc
