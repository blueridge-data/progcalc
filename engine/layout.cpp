#include "layout.h"

#include "error.h"

#include <algorithm>
#include <cctype>

namespace progcalc
{

namespace
{

constexpr int TOP_BIT = 63;

bool IsSeparator(char c)
{
    return std::isspace(static_cast<unsigned char>(c)) != 0 || c == ',';
}

bool IsNameCharacter(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

} // namespace

std::vector<Field> ParseLayout(std::string_view spec)
{
    std::vector<Field> fields;
    size_t pos = 0;
    while (true)
    {
        while (pos < spec.size() && IsSeparator(spec[pos]))
        {
            ++pos;
        }
        if (pos == spec.size())
        {
            break;
        }

        // The field as typed, up to the next separator, for messages.
        size_t end = pos;
        while (end < spec.size() && !IsSeparator(spec[end]))
        {
            ++end;
        }
        const std::string item(spec.substr(pos, end - pos));
        const auto unreadable = [&item]() {
            return Error("Can't read '" + item + "': write a field as NAME[bit] or NAME[hi:lo]");
        };

        size_t at = pos;
        while (at < end && IsNameCharacter(spec[at]))
        {
            ++at;
        }
        Field field{std::string(spec.substr(pos, at - pos))};
        if (field.name.empty() || at == end || spec[at] != '[')
        {
            throw unreadable();
        }
        ++at;

        // A bit number, at most 63; a longer run of digits is past it however it reads.
        const auto readBit = [&]() {
            const size_t start = at;
            while (at < end && IsDigit(spec[at]))
            {
                ++at;
            }
            if (at == start)
            {
                throw unreadable();
            }
            const std::string digits(spec.substr(start, at - start));
            if (digits.size() > 2 || std::stoi(digits) > TOP_BIT)
            {
                throw Error("Bit " + digits + " in '" + item + "' is past bit 63");
            }
            return std::stoi(digits);
        };
        const int first = readBit();
        int second = first;
        if (at < end && spec[at] == ':')
        {
            ++at;
            second = readBit();
        }
        if (at + 1 != end || spec[at] != ']')
        {
            throw unreadable();
        }
        // [lo:hi] is read as [hi:lo], as progcalc.el reads it.
        field.high = std::max(first, second);
        field.low = std::min(first, second);

        for (const Field &other : fields)
        {
            if (other.name == field.name)
            {
                throw Error("Two fields are called '" + field.name + "'");
            }
            if (field.low <= other.high && other.low <= field.high)
            {
                throw Error("'" + item + "' overlaps " + other.name);
            }
        }
        fields.push_back(field);
        pos = end;
    }
    if (fields.empty())
    {
        throw Error("No fields yet: write them as NAME[bit] or NAME[hi:lo], as in EN[0] MODE[3:1]");
    }
    return fields;
}

const std::vector<Layout> &BuiltInLayouts()
{
    static const std::vector<Layout> layouts{
        {"x86 EFLAGS", "CF[0] PF[2] AF[4] ZF[6] SF[7] TF[8] IF[9] DF[10] OF[11] IOPL[13:12] NT[14] RF[16] VM[17] "
                       "AC[18] VIF[19] VIP[20] ID[21]"},
        {"IEEE half", "SIGN[15] EXP[14:10] MANT[9:0]"},
        {"IEEE float", "SIGN[31] EXP[30:23] MANT[22:0]"},
        {"IEEE double", "SIGN[63] EXP[62:52] MANT[51:0]"},
        {"Unix mode", "TYPE[15:12] SUID[11] SGID[10] STICKY[9] USER[8:6] GROUP[5:3] OTHER[2:0]"},
        {"RGB565", "R[15:11] G[10:5] B[4:0]"},
    };
    return layouts;
}

} // namespace progcalc
