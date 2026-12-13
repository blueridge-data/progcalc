#include "parser.h"

#include "error.h"
#include "tokenizer.h"

#include <array>
#include <initializer_list>

namespace progcalc
{
namespace
{

using Level = std::initializer_list<std::string_view>;

// Binary operators grouped by precedence, lowest first, as in C.
const std::array<Level, 10> BINARY_LEVELS = {
    Level{"||"},
    Level{"&&"},
    Level{"|"},
    Level{"^"},
    Level{"&"},
    Level{"==", "!="},
    Level{"<", ">", "<=", ">="},
    Level{"<<", ">>"},
    Level{"+", "-"},
    Level{"*", "/", "%"},
};

class Parser
{
  public:
    explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens))
    {
    }

    ParsedInput ParseInput()
    {
        ParsedInput input{std::nullopt, Node{NodeKind::Integer}};

        if (tokens_.size() >= 2 && tokens_[0].kind == TokenKind::Name && tokens_[1].kind == TokenKind::Operator &&
            tokens_[1].text == "=")
        {
            input.assignedName = tokens_[0].text;
            if (input.assignedName == "ans" || input.assignedName == "pin")
            {
                throw Error("'" + *input.assignedName + "' is reserved and can't be assigned");
            }
            next_ = 2;
        }

        input.tree = ParseExpression();
        if (next_ < tokens_.size())
        {
            throw Error("Unexpected '" + tokens_[next_].text + "'");
        }
        return input;
    }

  private:
    Node ParseExpression()
    {
        return ParseLevel(0);
    }

    // A left-associative chain of the operators at one precedence level.
    Node ParseLevel(size_t level)
    {
        if (level == BINARY_LEVELS.size())
        {
            return ParseUnary();
        }

        Node lhs = ParseLevel(level + 1);
        while (NextIsOperator(BINARY_LEVELS[level]))
        {
            Node node{NodeKind::Binary, Take().text};
            node.children.push_back(std::move(lhs));
            node.children.push_back(ParseLevel(level + 1));
            lhs = std::move(node);
        }
        return lhs;
    }

    Node ParseUnary()
    {
        if (!NextIsOperator({"-", "+", "~", "!"}))
        {
            return ParsePower();
        }

        const std::string op = Take().text;
        Node operand = ParseUnary();

        // A float literal is negated before it becomes bits: the bits of -1.5 are not the two's
        // complement of the bits of 1.5. One like "1e3", which integer mode reads as a whole
        // number, is negated as integers are, when it is evaluated.
        if (operand.kind == NodeKind::Float && !operand.integerForm && (op == "-" || op == "+"))
        {
            if (op == "-")
            {
                operand.doubleValue = -operand.doubleValue;
                operand.singleValue = -operand.singleValue;
            }
            return operand;
        }

        Node node{NodeKind::Unary, op};
        node.children.push_back(std::move(operand));
        return node;
    }

    // A primary, optionally raised to a power. The exponent may itself be unary or a power,
    // which makes ** right-associative.
    Node ParsePower()
    {
        Node base = ParsePrimary();
        if (!NextIsOperator({"**"}))
        {
            return base;
        }

        Take();
        Node node{NodeKind::Binary, "**"};
        node.children.push_back(std::move(base));
        node.children.push_back(ParseUnary());
        return node;
    }

    Node ParsePrimary()
    {
        if (next_ >= tokens_.size())
        {
            throw Error("Incomplete expression");
        }

        const Token token = Take();
        switch (token.kind)
        {
        case TokenKind::Integer: {
            Node node{NodeKind::Integer, token.text};
            node.integer = token.integer;
            node.exceeds64Bits = token.exceeds64Bits;
            node.realValue = token.realValue;
            return node;
        }
        case TokenKind::Float: {
            Node node{NodeKind::Float, token.text};
            node.doubleValue = token.doubleValue;
            node.singleValue = token.singleValue;
            node.single = token.single;
            node.integerForm = token.integerForm;
            node.whole = token.whole;
            node.integer = token.integer;
            node.exceeds64Bits = token.exceeds64Bits;
            return node;
        }
        case TokenKind::Name:
            if (NextIsOperator({"("}))
            {
                Take();
                Node node{NodeKind::Call, token.text};
                node.children = ParseArguments();
                return node;
            }
            return Node{NodeKind::Variable, token.text};
        case TokenKind::Operator:
            if (token.text == "(")
            {
                Node inner = ParseExpression();
                if (!NextIsOperator({")"}))
                {
                    throw Error("Missing ')'");
                }
                Take();
                return inner;
            }
            break;
        }
        throw Error("Unexpected '" + token.text + "'");
    }

    // Arguments up to and including the closing parenthesis.
    std::vector<Node> ParseArguments()
    {
        std::vector<Node> arguments;
        if (NextIsOperator({")"}))
        {
            Take();
            return arguments;
        }

        while (true)
        {
            arguments.push_back(ParseExpression());
            if (NextIsOperator({","}))
            {
                Take();
            }
            else if (NextIsOperator({")"}))
            {
                Take();
                return arguments;
            }
            else
            {
                throw Error("Expected ',' or ')'");
            }
        }
    }

    bool NextIsOperator(Level operators) const
    {
        if (next_ >= tokens_.size() || tokens_[next_].kind != TokenKind::Operator)
        {
            return false;
        }
        for (std::string_view op : operators)
        {
            if (tokens_[next_].text == op)
            {
                return true;
            }
        }
        return false;
    }

    const Token &Take()
    {
        return tokens_[next_++];
    }

    std::vector<Token> tokens_;
    size_t next_ = 0;
};

} // namespace

ParsedInput Parse(std::string_view text, int radix)
{
    return Parser(Tokenize(text, radix)).ParseInput();
}

} // namespace progcalc
