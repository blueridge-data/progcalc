#include "ieee754.h"

#include <cstring>

namespace progcalc
{

// memcpy is the defined way to read a float's bits in C++17; std::bit_cast needs C++20.
uint32_t SingleBits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

uint64_t DoubleBits(double value)
{
    uint64_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}

} // namespace progcalc
