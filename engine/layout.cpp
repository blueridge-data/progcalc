#include "layout.h"

#include "error.h"
#include "evaluator.h"
#include "format.h"
#include "parser.h"
#include "word.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdio>
#include <ctime>
#include <limits>

namespace progcalc
{

namespace
{

constexpr int TOP_BIT = 63;

bool IsSpace(char c)
{
    return std::isspace(static_cast<unsigned char>(c)) != 0;
}

bool IsSeparator(char c)
{
    return IsSpace(c) || c == ',';
}

bool IsNameCharacter(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool IsDigit(char c)
{
    return c >= '0' && c <= '9';
}

std::string Trim(std::string_view text)
{
    const size_t start = text.find_first_not_of(" \t\n");
    if (start == std::string_view::npos)
    {
        return {};
    }
    const size_t end = text.find_last_not_of(" \t\n");
    return std::string(text.substr(start, end - start + 1));
}

// A whole number as a names view writes its values: decimal, or with 0x, 0o or 0b.
std::optional<uint64_t> ReadNumber(std::string_view text)
{
    int base = 10;
    if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
    {
        base = 16;
    }
    else if (text.size() > 2 && text[0] == '0' && (text[1] == 'o' || text[1] == 'O'))
    {
        base = 8;
    }
    else if (text.size() > 2 && text[0] == '0' && (text[1] == 'b' || text[1] == 'B'))
    {
        base = 2;
    }
    if (base != 10)
    {
        text.remove_prefix(2);
    }
    uint64_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, base);
    if (error != std::errc() || end != text.data() + text.size() || text.empty())
    {
        return std::nullopt;
    }
    return value;
}

// Reads the view after "as", from pos, for the field item names in messages.
View ReadView(std::string_view spec, size_t &pos, const std::string &item)
{
    const auto unknown = [&item](const std::string &what) {
        return Error("'" + what + "' isn't a view for " + item +
                     ": use ip4, mac, time, time_ms, signed, char, {0 name, 1 name} or (an expression of x)");
    };
    while (pos < spec.size() && IsSpace(spec[pos]))
    {
        ++pos;
    }
    if (pos == spec.size())
    {
        throw unknown("");
    }

    View view;
    if (spec[pos] == '(')
    {
        // To the matching parenthesis.
        const size_t start = pos;
        int depth = 0;
        for (; pos < spec.size(); ++pos)
        {
            depth += spec[pos] == '(' ? 1 : spec[pos] == ')' ? -1 : 0;
            if (depth == 0)
            {
                break;
            }
        }
        if (pos == spec.size())
        {
            throw Error("The expression for " + item + " is missing a )");
        }
        view.kind = View::Kind::Expression;
        view.expression = Trim(spec.substr(start + 1, pos - start - 1));
        ++pos;
        if (view.expression.empty())
        {
            throw Error("The expression for " + item + " is empty: use x for the field's value");
        }
        try
        {
            Parse(view.expression, 10);
        }
        catch (const Error &error)
        {
            throw Error("In the expression for " + item + ": " + error.what());
        }
        // A unit, in quotes.
        size_t look = pos;
        while (look < spec.size() && IsSpace(spec[look]))
        {
            ++look;
        }
        if (look < spec.size() && spec[look] == '"')
        {
            const size_t close = spec.find('"', look + 1);
            if (close == std::string_view::npos)
            {
                throw Error("The unit for " + item + " is missing its closing \"");
            }
            view.unit = Trim(spec.substr(look + 1, close - look - 1));
            pos = close + 1;
        }
        return view;
    }

    if (spec[pos] == '{')
    {
        const size_t close = spec.find('}', pos);
        if (close == std::string_view::npos)
        {
            throw Error("The names for " + item + " are missing a }");
        }
        view.kind = View::Kind::Names;
        std::string_view entries = spec.substr(pos + 1, close - pos - 1);
        pos = close + 1;
        while (!entries.empty())
        {
            const size_t comma = entries.find(',');
            const std::string entry = Trim(entries.substr(0, comma));
            entries = comma == std::string_view::npos ? std::string_view() : entries.substr(comma + 1);
            if (entry.empty())
            {
                continue;
            }
            const size_t space = entry.find_first_of(" \t");
            const auto value = ReadNumber(entry.substr(0, space));
            const std::string name = space == std::string::npos ? std::string() : Trim(entry.substr(space));
            if (!value || name.empty())
            {
                throw Error("Can't read '" + entry + "' in the names for " + item + ": write them as {0 idle, 1 rx}");
            }
            view.names.emplace_back(*value, name);
        }
        if (view.names.empty())
        {
            throw Error("The names for " + item + " are empty: write them as {0 idle, 1 rx}");
        }
        return view;
    }

    const size_t start = pos;
    while (pos < spec.size() && IsNameCharacter(spec[pos]))
    {
        ++pos;
    }
    const std::string word(spec.substr(start, pos - start));
    static const std::pair<const char *, View::Kind> KINDS[] = {
        {"ip4", View::Kind::Ip4},        {"mac", View::Kind::Mac},       {"time", View::Kind::Time},
        {"time_ms", View::Kind::TimeMs}, {"signed", View::Kind::Signed}, {"char", View::Kind::Char},
    };
    for (const auto &[name, kind] : KINDS)
    {
        if (word == name)
        {
            view.kind = kind;
            return view;
        }
    }
    if (word.empty())
    {
        // Not a word at all: show what was there, up to the next separator.
        size_t end = pos;
        while (end < spec.size() && !IsSeparator(spec[end]))
        {
            ++end;
        }
        throw unknown(std::string(spec.substr(start, end - start)));
    }
    throw unknown(word);
}

// Whether a field of width bits can have its view; why not, if it can't.
void CheckViewFits(const Field &field, const std::string &item)
{
    const int width = field.high - field.low + 1;
    const auto needs = [&](int bits, const char *what) {
        if (width != bits)
        {
            throw Error(std::string(what) + " needs " + std::to_string(bits) + " bits; " + item + " has " +
                        std::to_string(width));
        }
    };
    switch (field.view.kind)
    {
    case View::Kind::Ip4:
        needs(32, "ip4");
        break;
    case View::Kind::Mac:
        needs(48, "mac");
        break;
    case View::Kind::Char:
        if (width > 8 && width % 8 != 0)
        {
            throw Error("char needs whole bytes; " + item + " has " + std::to_string(width) + " bits");
        }
        break;
    case View::Kind::Names:
        for (const auto &[value, name] : field.view.names)
        {
            if (width < 64 && value >> width != 0)
            {
                throw Error("The name " + name + " is for " + std::to_string(value) + ", which doesn't fit in " + item +
                            "'s " + std::to_string(width) + " bits");
            }
        }
        break;
    default:
        break;
    }
}

// A time in UTC, and where the computer is, from seconds and milliseconds since 1970.
ViewText FormatTime(uint64_t seconds, int milliseconds, bool withMilliseconds)
{
    if (seconds > static_cast<uint64_t>(std::numeric_limits<std::time_t>::max()))
    {
        return {"out of range", ""};
    }
    const auto time = static_cast<std::time_t>(seconds);
    std::tm utc{};
    std::tm local{};
    if (gmtime_r(&time, &utc) == nullptr || localtime_r(&time, &local) == nullptr || utc.tm_year + 1900 > 9999)
    {
        return {"out of range", ""};
    }
    char buffer[64];
    const auto format = [&](const std::tm &tm, const char *zone) {
        std::strftime(buffer, sizeof buffer, "%Y-%m-%d %H:%M:%S", &tm);
        std::string text = buffer;
        if (withMilliseconds)
        {
            char fraction[8];
            std::snprintf(fraction, sizeof fraction, ".%03d", milliseconds);
            text += fraction;
        }
        std::strftime(buffer, sizeof buffer, zone, &tm);
        return text + " " + buffer;
    };
    return {format(utc, "UTC"), format(local, "%Z")};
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
        const std::string word(spec.substr(pos, end - pos));
        const auto unreadable = [&word]() {
            return Error("Can't read '" + word + "': write a field as NAME[bit] or NAME[hi:lo]");
        };

        const size_t start = pos;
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
            const size_t digitsStart = at;
            while (at < end && IsDigit(spec[at]))
            {
                ++at;
            }
            if (at == digitsStart)
            {
                throw unreadable();
            }
            const std::string digits(spec.substr(digitsStart, at - digitsStart));
            if (digits.size() > 2 || std::stoi(digits) > TOP_BIT)
            {
                throw Error("Bit " + digits + " in '" + word + "' is past bit 63");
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
        pos = end;
        const std::string item(spec.substr(start, end - start));

        // "as" and a view, if they follow.
        size_t look = pos;
        while (look < spec.size() && IsSpace(spec[look]))
        {
            ++look;
        }
        if (spec.substr(look, 2) == "as" &&
            (look + 2 == spec.size() || IsSpace(spec[look + 2]) || spec[look + 2] == '(' || spec[look + 2] == '{'))
        {
            pos = look + 2;
            field.view = ReadView(spec, pos, item);
            CheckViewFits(field, item);
            if (pos < spec.size() && !IsSeparator(spec[pos]))
            {
                size_t after = pos;
                while (after < spec.size() && !IsSeparator(spec[after]))
                {
                    ++after;
                }
                throw Error("Can't read '" + std::string(spec.substr(pos, after - pos)) + "' after " + item +
                            "'s view");
            }
        }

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
    }
    if (fields.empty())
    {
        throw Error("No fields yet: write them as NAME[bit] or NAME[hi:lo], as in EN[0] MODE[3:1]");
    }
    return fields;
}

ViewText FormatView(const Field &field, uint64_t value, const std::map<std::string, uint64_t, std::less<>> &values)
{
    const int width = field.high - field.low + 1;
    const View &view = field.view;
    switch (view.kind)
    {
    case View::Kind::None:
        return {};
    case View::Kind::Ip4: {
        char text[16];
        std::snprintf(text, sizeof text, "%u.%u.%u.%u", static_cast<unsigned>((value >> 24) & 0xFF),
                      static_cast<unsigned>((value >> 16) & 0xFF), static_cast<unsigned>((value >> 8) & 0xFF),
                      static_cast<unsigned>(value & 0xFF));
        return {text, ""};
    }
    case View::Kind::Mac: {
        std::string text;
        for (int byte = 5; byte >= 0; --byte)
        {
            char part[4];
            std::snprintf(part, sizeof part, byte == 5 ? "%02x" : ":%02x",
                          static_cast<unsigned>((value >> (8 * byte)) & 0xFF));
            text += part;
        }
        return {text, ""};
    }
    case View::Kind::Time:
        return FormatTime(value, 0, false);
    case View::Kind::TimeMs:
        return FormatTime(value / 1000, static_cast<int>(value % 1000), true);
    case View::Kind::Signed:
        return {std::to_string(AsSigned(value, width)), ""};
    case View::Kind::Char: {
        // The highest byte first, as the bytes are written.
        std::string text = "'";
        for (int byte = (width <= 8 ? 1 : width / 8) - 1; byte >= 0; --byte)
        {
            const auto c = static_cast<unsigned char>((value >> (8 * byte)) & 0xFF);
            if (c >= 0x20 && c < 0x7F && c != '\'' && c != '\\')
            {
                text += static_cast<char>(c);
            }
            else
            {
                char escaped[8];
                std::snprintf(escaped, sizeof escaped, "\\x%02X", c);
                text += escaped;
            }
        }
        return {text + "'", ""};
    }
    case View::Kind::Names:
        for (const auto &[named, name] : view.names)
        {
            if (named == value)
            {
                return {name, ""};
            }
        }
        // Unnamed: the number.
        return {std::to_string(value), ""};
    case View::Kind::Expression: {
        Context context;
        context.bits = 64;
        context.isSigned = false;
        context.real = true;
        for (const auto &[name, fieldValue] : values)
        {
            context.variables[name] = fieldValue;
        }
        context.variables["x"] = value;
        const Value result = Evaluate(view.expression, context).value;
        std::string text = FormatDouble(ToReal(result, 64, false));
        // A whole number reads better without the ".0" real mode gives it.
        if (text.size() > 2 && text.compare(text.size() - 2, 2, ".0") == 0)
        {
            text.resize(text.size() - 2);
        }
        return {view.unit.empty() ? text : text + " " + view.unit, ""};
    }
    }
    return {};
}

std::optional<uint64_t> ParseViewValue(const Field &field, std::string_view typed)
{
    const std::string text = Trim(typed);
    const int width = field.high - field.low + 1;
    switch (field.view.kind)
    {
    case View::Kind::Ip4: {
        unsigned parts[4];
        char extra;
        if (std::sscanf(text.c_str(), "%3u.%3u.%3u.%3u%c", &parts[0], &parts[1], &parts[2], &parts[3], &extra) != 4 ||
            std::count(text.begin(), text.end(), '.') != 3)
        {
            return std::nullopt;
        }
        uint64_t value = 0;
        for (unsigned part : parts)
        {
            if (part > 255)
            {
                return std::nullopt;
            }
            value = value << 8 | part;
        }
        return value;
    }
    case View::Kind::Mac: {
        uint64_t value = 0;
        int count = 0;
        size_t at = 0;
        while (at <= text.size())
        {
            const size_t end = text.find_first_of(":-", at);
            const std::string part = text.substr(at, end == std::string::npos ? std::string::npos : end - at);
            const auto byte = ReadNumber("0x" + part);
            if (part.empty() || part.size() > 2 || !byte)
            {
                return std::nullopt;
            }
            value = value << 8 | *byte;
            ++count;
            if (end == std::string::npos)
            {
                break;
            }
            at = end + 1;
        }
        return count == 6 ? std::optional<uint64_t>(value) : std::nullopt;
    }
    case View::Kind::Time:
    case View::Kind::TimeMs: {
        // 2026-12-13, with a time if wanted: 14:05, 14:05:09, or 14:05:09.250 to the millisecond;
        // a T between them and a Z or UTC after are fine. Always UTC.
        std::string clean = text;
        for (const char *zone : {" UTC", "UTC", "Z"})
        {
            const std::string suffix = zone;
            if (clean.size() > suffix.size() && clean.compare(clean.size() - suffix.size(), suffix.size(), suffix) == 0)
            {
                clean.resize(clean.size() - suffix.size());
                break;
            }
        }
        std::replace(clean.begin(), clean.end(), 'T', ' ');
        std::tm tm{};
        int milliseconds = 0;
        char extra;
        const int read = std::sscanf(clean.c_str(), "%4d-%2d-%2d %2d:%2d:%2d.%3d%c", &tm.tm_year, &tm.tm_mon,
                                     &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec, &milliseconds, &extra);
        if (read != 3 && read != 5 && read != 6 && read != 7)
        {
            return std::nullopt;
        }
        if (read == 7 && field.view.kind == View::Kind::Time)
        {
            return std::nullopt;
        }
        tm.tm_year -= 1900;
        tm.tm_mon -= 1;
        const std::time_t seconds = timegm(&tm);
        if (seconds < 0)
        {
            return std::nullopt;
        }
        const auto value = static_cast<uint64_t>(seconds);
        return field.view.kind == View::Kind::Time ? value : value * 1000 + static_cast<uint64_t>(milliseconds);
    }
    case View::Kind::Char: {
        // In quotes, single or double, the highest byte first.
        if (text.size() < 2 || (text.front() != '\'' && text.front() != '"') || text.back() != text.front())
        {
            return std::nullopt;
        }
        const std::string inner = text.substr(1, text.size() - 2);
        if (inner.size() > static_cast<size_t>(width <= 8 ? 1 : width / 8))
        {
            return std::nullopt;
        }
        uint64_t value = 0;
        for (char c : inner)
        {
            value = value << 8 | static_cast<unsigned char>(c);
        }
        return value;
    }
    case View::Kind::Names:
        for (const auto &[value, name] : field.view.names)
        {
            if (name.size() == text.size() && std::equal(name.begin(), name.end(), text.begin(), [](char a, char b) {
                    return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
                }))
            {
                return value;
            }
        }
        return std::nullopt;
    default:
        return std::nullopt;
    }
}

const std::vector<Layout> &BuiltInLayouts()
{
    static const std::vector<Layout> layouts{
        {"x86 EFLAGS", "CF[0] PF[2] AF[4] ZF[6] SF[7] TF[8] IF[9] DF[10] OF[11] IOPL[13:12] NT[14] RF[16] VM[17] "
                       "AC[18] VIF[19] VIP[20] ID[21]"},
        {"IEEE half", "SIGN[15] EXP[14:10] MANT[9:0]"},
        {"IEEE float", "SIGN[31] EXP[30:23] MANT[22:0]"},
        {"IEEE double", "SIGN[63] EXP[62:52] MANT[51:0]"},
        {"IPv4 address", "ADDR[31:0] as ip4"},
        {"Unix time", "TIME[31:0] as time"},
        {"Unix time (ms)", "TIME[63:0] as time_ms"},
        {"Unix mode", "TYPE[15:12] SUID[11] SGID[10] STICKY[9] USER[8:6] GROUP[5:3] OTHER[2:0]"},
        {"RGB565", "R[15:11] G[10:5] B[4:0]"},
    };
    return layouts;
}

} // namespace progcalc
