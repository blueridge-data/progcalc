#include "evaluator.h"

#include "error.h"
#include "format.h"
#include "ieee754.h"
#include "word.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace progcalc
{
namespace
{

// Wide enough to hold the exact result of any operation on two 64-bit views except an unsigned
// product, which is checked for overflow separately. __extension__ keeps -Wpedantic quiet about
// the GCC/Clang type.
__extension__ typedef __int128 Wide;

struct Arity
{
    std::string_view name;
    size_t min;
    size_t max; // 0 means any number
};

const std::vector<Arity> INTEGER_FUNCTIONS = {
    {"rol", 2, 2},  {"ror", 2, 2},   {"popcount", 1, 1}, {"clz", 1, 1}, {"ctz", 1, 1}, {"bswap", 1, 1}, {"bit", 1, 1},
    {"mask", 2, 2}, {"field", 3, 3}, {"sext", 2, 2},     {"min", 1, 0}, {"max", 1, 0}, {"abs", 1, 1},
};

const std::vector<Arity> REAL_FUNCTIONS = {
    {"sqrt", 1, 1},  {"floor", 1, 1}, {"ceil", 1, 1}, {"round", 1, 1},
    {"trunc", 1, 1}, {"min", 1, 0},   {"max", 1, 0},  {"abs", 1, 1},
};

// Checks that name is a function of the current mode, called with a number of arguments it takes.
void CheckCall(const std::string &name, size_t count, const std::vector<Arity> &functions,
               const std::vector<Arity> &otherModeFunctions, const std::string &otherMode)
{
    const auto named = [&name](const Arity &arity) { return arity.name == name; };
    const auto arity = std::find_if(functions.begin(), functions.end(), named);
    if (arity == functions.end())
    {
        if (std::any_of(otherModeFunctions.begin(), otherModeFunctions.end(), named))
        {
            throw Error("'" + name + "' needs " + otherMode + " mode");
        }
        throw Error("Unknown function '" + name + "'");
    }

    if (count < arity->min || (arity->max != 0 && count > arity->max))
    {
        const size_t shown = arity->max != 0 ? arity->max : arity->min;
        const std::string range = arity->max == 0            ? "at least "
                                  : arity->min != arity->max ? std::to_string(arity->min) + " to "
                                                             : "";
        throw Error("'" + name + "' takes " + range + std::to_string(shown) + " argument" + (shown == 1 ? "" : "s"));
    }
}

// The low 64 bits of a finite double truncated toward zero, as the exact integer would have them.
uint64_t TruncatedLowBits(double x)
{
    const double magnitude = std::fabs(std::trunc(x));
    uint64_t bits;
    if (magnitude < 18446744073709551616.0)
    {
        bits = static_cast<uint64_t>(magnitude);
    }
    else
    {
        // Past 2^64, so the value is its 53-bit mantissa shifted left by at least 11: converting
        // it straight to an integer type would be undefined behaviour.
        int exponent;
        const double fraction = std::frexp(magnitude, &exponent);
        const uint64_t mantissa = static_cast<uint64_t>(std::ldexp(fraction, 53));
        const int shift = exponent - 53;
        bits = shift >= 64 ? 0 : mantissa << shift;
    }
    return x < 0 ? uint64_t{0} - bits : bits;
}

// Every value is kept masked to the word, as an unsigned bit pattern. The "view" is how the
// current mode reads it: two's complement in signed mode, plain unsigned otherwise.
class Evaluator
{
  public:
    explicit Evaluator(const Context &context) : context_(context), bits_(context.bits)
    {
    }

    uint64_t Evaluate(const Node &node)
    {
        switch (node.kind)
        {
        case NodeKind::Integer:
            if (node.exceeds64Bits || node.integer != Mask(node.integer))
            {
                flags_.truncated = true;
            }
            return Mask(node.integer);
        case NodeKind::Float:
            if (node.integerForm)
            {
                // "1e3" is 1000 here, as if its digits had been typed; only a whole number will do.
                if (!node.whole)
                {
                    throw Error("'" + node.name + "' is not a whole number");
                }
                if (node.exceeds64Bits || node.integer != Mask(node.integer))
                {
                    flags_.truncated = true;
                }
                return Mask(node.integer);
            }
            return FloatBits(node);
        case NodeKind::Variable:
            return Lookup(node.name);
        case NodeKind::Call: {
            std::vector<uint64_t> arguments;
            for (const Node &child : node.children)
            {
                arguments.push_back(Evaluate(child));
            }
            return Mask(Call(node.name, arguments));
        }
        case NodeKind::Unary:
            return Unary(node.name, Evaluate(node.children[0]));
        case NodeKind::Binary: {
            const uint64_t a = Evaluate(node.children[0]);
            const uint64_t b = Evaluate(node.children[1]);
            return Binary(node.name, a, b);
        }
        }
        return 0;
    }

    Flags GetFlags() const
    {
        return flags_;
    }

  private:
    uint64_t Mask(uint64_t value) const
    {
        return MaskToWidth(value, bits_);
    }

    // Wide to the word: converting to unsigned keeps the low 64 bits, then masking the rest.
    uint64_t Mask(Wide value) const
    {
        return MaskToWidth(static_cast<uint64_t>(value), bits_);
    }

    Wide View(uint64_t value) const
    {
        return context_.isSigned ? Wide{AsSigned(value, bits_)} : Wide{value};
    }

    // Whether an exact result fits the word without wrapping.
    bool Fits(Wide exact) const
    {
        if (context_.isSigned)
        {
            const Wide half = Wide{1} << (bits_ - 1);
            return exact >= -half && exact < half;
        }
        return exact >= 0 && exact < (Wide{1} << bits_);
    }

    void CheckFits(Wide exact)
    {
        if (!Fits(exact))
        {
            flags_.overflow = true;
        }
    }

    // A shift or rotate count, which can't be negative.
    Wide Count(uint64_t value) const
    {
        const Wide count = View(value);
        if (count < 0)
        {
            throw Error("Negative count " + ToString(count));
        }
        return count;
    }

    // A bit number inside the word.
    int BitIndex(uint64_t value) const
    {
        const Wide bit = View(value);
        if (bit < 0 || bit >= bits_)
        {
            throw Error("Bit " + ToString(bit) + " is outside the " + std::to_string(bits_) + "-bit word");
        }
        return static_cast<int>(bit);
    }

    static std::string ToString(Wide value)
    {
        // Views come from 64-bit values, so they always fit one of the 64-bit types.
        return value < 0 ? std::to_string(static_cast<int64_t>(value)) : std::to_string(static_cast<uint64_t>(value));
    }

    static uint64_t Ones(int width)
    {
        return width >= 64 ? ~uint64_t{0} : (uint64_t{1} << width) - 1;
    }

    static int BitLength(uint64_t value)
    {
        int length = 0;
        while (value != 0)
        {
            value >>= 1;
            ++length;
        }
        return length;
    }

    uint64_t FloatBits(const Node &node) const
    {
        if (bits_ < 32)
        {
            throw Error("Float literals need a 32- or 64-bit word");
        }
        if (node.single)
        {
            return SingleBits(node.singleValue);
        }
        if (bits_ == 32)
        {
            return SingleBits(static_cast<float>(node.doubleValue));
        }
        return DoubleBits(node.doubleValue);
    }

    uint64_t Lookup(const std::string &name)
    {
        if (name == "ans")
        {
            return ToInteger(context_.ans, bits_, &flags_);
        }
        if (name == "pin")
        {
            if (!context_.pin)
            {
                throw Error("Nothing is pinned");
            }
            return Mask(*context_.pin);
        }
        if (const auto variable = context_.variables.find(name); variable != context_.variables.end())
        {
            return ToInteger(variable->second, bits_, &flags_);
        }

        bool looksHex = true;
        for (char c : name)
        {
            looksHex =
                looksHex && ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') || c == '_');
        }
        if (looksHex)
        {
            throw Error("Unknown name '" + name + "' (for hex use HEX mode or 0x)");
        }
        throw Error("Unknown name '" + name + "'");
    }

    uint64_t Unary(const std::string &op, uint64_t a)
    {
        if (op == "-")
        {
            if (context_.isSigned)
            {
                CheckFits(-View(a));
            }
            return Mask(uint64_t{0} - a);
        }
        if (op == "~")
        {
            return Mask(~a);
        }
        if (op == "!")
        {
            return a == 0 ? 1 : 0;
        }
        return a;
    }

    uint64_t Binary(const std::string &op, uint64_t a, uint64_t b)
    {
        const Wide va = View(a);
        const Wide vb = View(b);

        // For + - and *, unsigned 64-bit arithmetic wraps to exactly the right low bits; the
        // exact result in Wide only decides whether it overflowed.
        if (op == "+")
        {
            CheckFits(va + vb);
            return Mask(a + b);
        }
        if (op == "-")
        {
            CheckFits(va - vb);
            return Mask(a - b);
        }
        if (op == "*")
        {
            Wide product;
            if (__builtin_mul_overflow(va, vb, &product))
            {
                // Two unsigned 64-bit views can reach 2^128, past Wide; that certainly overflows.
                flags_.overflow = true;
            }
            else
            {
                CheckFits(product);
            }
            return Mask(a * b);
        }
        if (op == "/" || op == "%")
        {
            if (b == 0)
            {
                throw Error("Division by zero");
            }
            // Both truncate toward zero, as in C. In Wide, INT64_MIN / -1 is defined: it gives
            // 2^63, which then flags overflow.
            const Wide exact = op == "/" ? va / vb : va % vb;
            CheckFits(exact);
            return Mask(exact);
        }
        if (op == "**")
        {
            return Power(a, b);
        }
        if (op == "<<")
        {
            return ShiftLeft(a, Count(b));
        }
        if (op == ">>")
        {
            return ShiftRight(a, Count(b));
        }
        if (op == "&")
        {
            return a & b;
        }
        if (op == "|")
        {
            return a | b;
        }
        if (op == "^")
        {
            return a ^ b;
        }
        if (op == "==")
        {
            return a == b;
        }
        if (op == "!=")
        {
            return a != b;
        }
        if (op == "<")
        {
            return va < vb;
        }
        if (op == ">")
        {
            return va > vb;
        }
        if (op == "<=")
        {
            return va <= vb;
        }
        if (op == ">=")
        {
            return va >= vb;
        }
        if (op == "&&")
        {
            return a != 0 && b != 0;
        }
        if (op == "||")
        {
            return a != 0 || b != 0;
        }
        throw Error("Unknown operator '" + op + "'");
    }

    uint64_t ShiftLeft(uint64_t a, Wide count)
    {
        // Shifting by the word size or more is undefined behaviour in C++, so it has its own case.
        if (count >= bits_)
        {
            if (a != 0)
            {
                flags_.overflow = true;
            }
            return 0;
        }
        // Multiplying rather than shifting: left-shifting a negative value is undefined before
        // C++20. The view is at most 2^63 in size and the factor at most 2^63, so it fits Wide.
        CheckFits(View(a) * (Wide{1} << count));
        return Mask(a << count);
    }

    // Arithmetic in signed mode (the sign fills in from the left), logical otherwise.
    uint64_t ShiftRight(uint64_t a, Wide count) const
    {
        if (!context_.isSigned)
        {
            return count >= 64 ? 0 : a >> count;
        }

        const int64_t value = AsSigned(a, bits_);
        if (count >= 64)
        {
            return Mask(value < 0 ? ~uint64_t{0} : 0);
        }
        // Right-shifting a negative value is implementation-defined before C++20, so a negative
        // one is complemented, shifted as a positive value, and complemented back.
        const int shift = static_cast<int>(count);
        const int64_t shifted = value < 0 ? ~(~value >> shift) : value >> shift;
        return Mask(static_cast<uint64_t>(shifted));
    }

    uint64_t Power(uint64_t a, uint64_t b)
    {
        const Wide exponent = View(b);
        if (exponent < 0)
        {
            throw Error("Negative exponent");
        }
        const Wide base = View(a);

        // The value, by repeated squaring in wrapping unsigned arithmetic, which gives the right
        // low bits whatever the size of the exact result.
        uint64_t result = 1;
        uint64_t square = a;
        for (Wide e = exponent; e > 0; e >>= 1)
        {
            if ((e & 1) != 0)
            {
                result *= square;
            }
            square *= square;
        }

        // Whether it overflowed. Bases -1, 0 and 1 never grow. Any other base at least doubles
        // with each multiplication, so within 65 steps the exact result has either been
        // completed or left the word. A step from just under 2^64 can pass Wide itself, which
        // also means it left the word.
        if (base < -1 || base > 1)
        {
            Wide exact = 1;
            for (Wide e = 0; e < exponent; ++e)
            {
                if (__builtin_mul_overflow(exact, base, &exact) || !Fits(exact))
                {
                    flags_.overflow = true;
                    break;
                }
            }
        }
        return Mask(result);
    }

    uint64_t Call(const std::string &name, const std::vector<uint64_t> &args)
    {
        CheckCall(name, args.size(), INTEGER_FUNCTIONS, REAL_FUNCTIONS, "real");

        if (name == "rol")
        {
            return RotateLeft(args[0], static_cast<int>(Count(args[1]) % bits_));
        }
        if (name == "ror")
        {
            return RotateLeft(args[0], static_cast<int>((bits_ - Count(args[1]) % bits_) % bits_));
        }
        if (name == "popcount")
        {
            int count = 0;
            for (uint64_t x = args[0]; x != 0; x &= x - 1)
            {
                ++count;
            }
            return static_cast<uint64_t>(count);
        }
        if (name == "clz")
        {
            return static_cast<uint64_t>(bits_ - BitLength(args[0]));
        }
        if (name == "ctz")
        {
            // Isolating the lowest set bit leaves one bit, whose length is its position plus one.
            return args[0] == 0 ? static_cast<uint64_t>(bits_)
                                : static_cast<uint64_t>(BitLength(args[0] & (~args[0] + 1)) - 1);
        }
        if (name == "bswap")
        {
            uint64_t result = 0;
            for (int i = 0; i < bits_ / 8; ++i)
            {
                result = (result << 8) | ((args[0] >> (8 * i)) & 0xFF);
            }
            return result;
        }
        if (name == "bit")
        {
            return uint64_t{1} << BitIndex(args[0]);
        }
        if (name == "mask" || name == "field")
        {
            const size_t hiArg = name == "mask" ? 0 : 1;
            const int hi = BitIndex(args[hiArg]);
            const int lo = BitIndex(args[hiArg + 1]);
            const int low = std::min(hi, lo);
            const uint64_t ones = Ones(std::max(hi, lo) - low + 1);
            return name == "mask" ? ones << low : (args[0] >> low) & ones;
        }
        if (name == "sext")
        {
            const Wide width = View(args[1]);
            if (width < 1 || width > bits_)
            {
                throw Error("Width " + ToString(width) + " is outside 1.." + std::to_string(bits_));
            }
            return static_cast<uint64_t>(AsSigned(args[0], static_cast<int>(width)));
        }
        if (name == "min" || name == "max")
        {
            uint64_t best = args[0];
            for (uint64_t arg : args)
            {
                if (name == "min" ? View(arg) < View(best) : View(arg) > View(best))
                {
                    best = arg;
                }
            }
            return best;
        }
        // abs reads its argument as signed whatever the mode.
        const int64_t value = AsSigned(args[0], bits_);
        if (value >= 0)
        {
            return args[0];
        }
        CheckFitsSigned(-Wide{value});
        return uint64_t{0} - args[0];
    }

    void CheckFitsSigned(Wide exact)
    {
        if (exact >= (Wide{1} << (bits_ - 1)))
        {
            flags_.overflow = true;
        }
    }

    uint64_t RotateLeft(uint64_t x, int count) const
    {
        // A rotate by 0 would otherwise shift right by the whole word, undefined at 64 bits.
        if (count == 0)
        {
            return x;
        }
        return Mask((x << count) | (x >> (bits_ - count)));
    }

    const Context &context_;
    const int bits_;
    Flags flags_;
};

// The same trees evaluated in doubles, following IEEE-754: division by zero gives an infinity
// or NaN rather than an error. Bitwise operators and the bit functions need integer mode.
class RealEvaluator
{
  public:
    explicit RealEvaluator(const Context &context) : context_(context)
    {
    }

    double Evaluate(const Node &node) const
    {
        const double value = Step(node);
        return context_.realBits == 32 ? static_cast<double>(static_cast<float>(value)) : value;
    }

  private:
    double Step(const Node &node) const
    {
        switch (node.kind)
        {
        case NodeKind::Integer:
            return node.realValue;
        case NodeKind::Float:
            // 1.5f is rounded to single precision.
            return node.single ? static_cast<double>(node.singleValue) : node.doubleValue;
        case NodeKind::Variable:
            return Lookup(node.name);
        case NodeKind::Call: {
            std::vector<double> arguments;
            for (const Node &child : node.children)
            {
                arguments.push_back(Evaluate(child));
            }
            return Call(node.name, arguments);
        }
        case NodeKind::Unary:
            return Unary(node.name, Evaluate(node.children[0]));
        case NodeKind::Binary: {
            const double a = Evaluate(node.children[0]);
            const double b = Evaluate(node.children[1]);
            return Binary(node.name, a, b);
        }
        }
        return 0.0;
    }

    static double Bool(bool condition)
    {
        return condition ? 1.0 : 0.0;
    }

    [[noreturn]] static void IntegerOnly(const std::string &op)
    {
        throw Error("'" + op + "' needs integer mode");
    }

    double Lookup(const std::string &name) const
    {
        if (name == "ans")
        {
            return ToReal(context_.ans, context_.bits, context_.isSigned);
        }
        if (name == "pin")
        {
            if (!context_.pin)
            {
                throw Error("Nothing is pinned");
            }
            return RealOf(*context_.pin, context_.realBits);
        }
        if (const auto variable = context_.variables.find(name); variable != context_.variables.end())
        {
            return ToReal(variable->second, context_.bits, context_.isSigned);
        }
        if (name == "pi")
        {
            // Emacs's float-pi: the double nearest to pi.
            return 3.14159265358979323846;
        }

        std::string lower = name;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (lower == "inf")
        {
            return HUGE_VAL;
        }
        if (lower == "nan")
        {
            return std::nan("");
        }
        throw Error("Unknown name '" + name + "'");
    }

    static double Unary(const std::string &op, double a)
    {
        if (op == "-")
        {
            return -a;
        }
        if (op == "+")
        {
            return a;
        }
        if (op == "!")
        {
            return Bool(a == 0);
        }
        IntegerOnly(op);
    }

    static double Binary(const std::string &op, double a, double b)
    {
        if (op == "+")
        {
            return a + b;
        }
        if (op == "-")
        {
            return a - b;
        }
        if (op == "*")
        {
            return a * b;
        }
        if (op == "/")
        {
            return a / b;
        }
        if (op == "%")
        {
            // C's fmod, written as the Emacs version computes it: the remainder of the magnitudes,
            // given the sign of a. That also gives a NaN result the same sign bit, which the
            // panels show.
            return std::copysign(std::fmod(std::fabs(a), std::fabs(b)), a);
        }
        if (op == "**")
        {
            return std::pow(a, b);
        }
        if (op == "==")
        {
            return Bool(a == b);
        }
        if (op == "!=")
        {
            return Bool(a != b);
        }
        if (op == "<")
        {
            return Bool(a < b);
        }
        if (op == ">")
        {
            return Bool(a > b);
        }
        if (op == "<=")
        {
            return Bool(a <= b);
        }
        if (op == ">=")
        {
            return Bool(a >= b);
        }
        // NaN compares unequal to everything, 0 included, so it counts as true.
        if (op == "&&")
        {
            return Bool(a != 0 && b != 0);
        }
        if (op == "||")
        {
            return Bool(a != 0 || b != 0);
        }
        IntegerOnly(op);
    }

    static double Call(const std::string &name, const std::vector<double> &args)
    {
        CheckCall(name, args.size(), REAL_FUNCTIONS, INTEGER_FUNCTIONS, "integer");

        if (name == "sqrt")
        {
            return std::sqrt(args[0]);
        }
        if (name == "floor")
        {
            return std::floor(args[0]);
        }
        if (name == "ceil")
        {
            return std::ceil(args[0]);
        }
        if (name == "round")
        {
            // Halfway cases go away from zero, as C's round does. Written the way the Emacs
            // version computes it, so the two agree on every input.
            const double whole = std::trunc(args[0]);
            return std::fabs(args[0] - whole) >= 0.5 ? whole + std::copysign(1.0, args[0]) : whole;
        }
        if (name == "trunc")
        {
            return std::trunc(args[0]);
        }
        if (name == "min" || name == "max")
        {
            // As in Emacs: any NaN makes the result NaN, and of equal values the first wins.
            double best = args[0];
            for (double arg : args)
            {
                if (std::isnan(arg))
                {
                    return arg;
                }
                if (name == "min" ? arg < best : arg > best)
                {
                    best = arg;
                }
            }
            return best;
        }
        return std::fabs(args[0]);
    }

    const Context &context_;
};

} // namespace

Evaluation Evaluate(std::string_view text, const Context &context)
{
    ParsedInput input = Parse(text, context.radix);
    Evaluation evaluation;
    evaluation.assignedName = std::move(input.assignedName);
    if (context.real)
    {
        evaluation.value = RealEvaluator(context).Evaluate(input.tree);
        return evaluation;
    }

    Evaluator evaluator(context);
    evaluation.value = evaluator.Evaluate(input.tree);
    evaluation.flags = evaluator.GetFlags();
    return evaluation;
}

uint64_t ToInteger(const Value &value, int bits, Flags *flags)
{
    if (const auto *integer = std::get_if<uint64_t>(&value))
    {
        return MaskToWidth(*integer, bits);
    }

    const double real = std::get<double>(value);
    const bool finite = std::isfinite(real);
    if (flags != nullptr && (!finite || real != std::trunc(real)))
    {
        flags->truncated = true;
    }
    return finite ? MaskToWidth(TruncatedLowBits(real), bits) : 0;
}

double ToReal(const Value &value, int bits, bool isSigned)
{
    if (const auto *real = std::get_if<double>(&value))
    {
        return *real;
    }

    const uint64_t word = MaskToWidth(std::get<uint64_t>(value), bits);
    return isSigned ? static_cast<double>(AsSigned(word, bits)) : static_cast<double>(word);
}

} // namespace progcalc
