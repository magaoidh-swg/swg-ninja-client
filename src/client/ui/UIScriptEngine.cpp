#include "UIScriptEngine.h"
#include "UIBaseObject.h"
#include "UILowerString.h"
#include "UIUtils.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace
{
    typedef std::vector<std::string> Tokens;
    struct Expr
    {
        explicit Expr(const std::string &v) : value(v), parent(nullptr), lhs(nullptr), rhs(nullptr) {}
        ~Expr()
        {
            delete lhs;
            delete rhs;
        }
        std::string value;
        Expr *parent;
        Expr *lhs;
        Expr *rhs;
    };
    // Values read directly from original UIScriptEngine vtable
    // GetBinaryOperatorPrecedence (larger means tighter binding).
    int precedence(const std::string &s)
    {
        if (s == "=")
            return 1;
        if (s == "||")
            return 2;
        if (s == "&&")
            return 3;
        if (s == "==" || s == "!=")
            return 4;
        if (s == "<" || s == "<=" || s == ">" || s == ">=")
            return 5;
        if (s == "+" || s == "-")
            return 6;
        if (s == "*" || s == "/")
            return 7;
        return 0;
    }
    bool tokenize(const std::string &script, std::vector<Tokens> &lines)
    {
        // uses these exact operator characters; notably <, > and ?
        // are not token delimiters in this executable.
        static const std::string operators = "()+-*/&|!=";
        Tokens tokens;
        std::string token;
        char quote = 0;
        for (char ch : script)
        {
            if (ch == '\n')
            {
                if (quote)
                    return false;
                if (!token.empty())
                {
                    tokens.push_back(token);
                    token.clear();
                }
                if (!tokens.empty())
                {
                    lines.push_back(tokens);
                    tokens.clear();
                }
                continue;
            }
            if (quote)
            {
                if (ch == quote)
                {
                    tokens.push_back(token);
                    token.clear();
                    quote = 0;
                }
                else
                    token.push_back(ch);
                continue;
            }
            if (std::isspace(static_cast<unsigned char>(ch)))
            {
                if (!token.empty())
                {
                    tokens.push_back(token);
                    token.clear();
                }
                continue;
            }
            if (!token.empty())
            {
                bool flush = false;
                if (operators.find(ch) != std::string::npos)
                {
                    if (ch == '&' || ch == '|')
                        flush = (token.size() != 1 || token[0] != ch);
                    else if (ch == '!')
                        flush = (token.size() != 1 || token[0] != '=');
                    else if (ch == '=')
                        flush = (token.size() != 1 || token[0] != '=');
                    else
                        flush = true;
                }
                else if (operators.find(token[0]) != std::string::npos)
                    flush = true;
                if (flush)
                {
                    tokens.push_back(token);
                    token.clear();
                }
            }
            if (ch == '\'' || ch == '"')
            {
                quote = ch;
                continue;
            }
            token.push_back(ch);
        }
        if (quote)
            return false;
        if (!token.empty())
            tokens.push_back(token);
        if (!tokens.empty())
            lines.push_back(tokens);
        return true;
    }
    void wrap(Expr *&root, Expr *child, const std::string &value)
    {
        Expr *n = new Expr(value);
        n->lhs = child;
        n->parent = child->parent;
        if (n->parent)
            n->parent->rhs = n;
        else
            root = n;
        child->parent = n;
    }
    bool build(const Tokens &tokens, Expr *&root)
    {
        root = nullptr;
        for (size_t i = 0; i < tokens.size(); ++i)
        {
            const std::string &v = tokens[i];
            if (v == "(")
            {
                Tokens sub;
                int depth = 0;
                ++i;
                while (i < tokens.size())
                {
                    if (tokens[i] == ")")
                    {
                        if (!depth)
                            break;
                        --depth;
                    }
                    else if (tokens[i] == "(")
                        ++depth;
                    sub.push_back(tokens[i++]);
                }
                if (depth != 0)
                    return false;
                Expr *child = nullptr;
                if (!build(sub, child))
                {
                    delete child;
                    return false;
                }
                if (!child)
                    return false;
                if (!root)
                    root = child;
                else
                {
                    Expr *p = root;
                    if (p->lhs)
                    {
                        while (p->rhs)
                            p = p->rhs;
                        p->rhs = child;
                    }
                    else
                        p->lhs = child;
                    child->parent = p;
                }
                continue; // continues with tokens after the closing parenthesis
            }
            if (v == ")")
                return false;
            if (!root)
            {
                root = new Expr(v);
                continue;
            }
            Expr *right = root;
            while (right->rhs)
                right = right->rhs;
            if (right->value == "!")
            {
                if (right->lhs)
                    wrap(root, right, v);
                else
                {
                    right->lhs = new Expr(v);
                    right->lhs->parent = right;
                }
            }
            else if (precedence(right->value) < precedence(v))
                wrap(root, right, v);
            else
            {
                Expr *p = right->parent;
                while (p && precedence(p->value) >= precedence(v))
                    p = p->parent;
                if (p)
                    wrap(root, p, v);
                else
                {
                    right->rhs = new Expr(v);
                    right->rhs->parent = right;
                }
            }
        }
        return true;
    }
    bool evaluate(Expr *e, UIBaseObject *context)
    {
        if (!e)
            return true;
        if (e->rhs && !evaluate(e->rhs, context))
            return false;
        const std::string op = e->value;
        if (op == "=")
        {
            if (e->lhs && e->rhs)
            {
                if (context)
                    context->SetProperty(UILowerString(e->lhs->value), UIUnicode::narrowToWide(e->rhs->value));
                e->value = e->rhs->value;
            }
            return true;
        }
        if (e->lhs && !evaluate(e->lhs, context))
            return false;
        if ((op == "==" || op == "!=") && e->lhs && e->rhs)
        {
            const bool eq = _stricmp(e->lhs->value.c_str(), e->rhs->value.c_str()) == 0;
            UIUtils::FormatBoolean(e->value, op == "==" ? eq : !eq);
        }
        else if ((op == "<" || op == "<=" || op == ">" || op == ">=") && e->lhs && e->rhs)
        {
            const float a = static_cast<float>(std::atof(e->lhs->value.c_str())), b = static_cast<float>(std::atof(e->rhs->value.c_str()));
            UIUtils::FormatBoolean(e->value, op == "<" ? a < b : op == "<=" ? a <= b : op == ">" ? a > b : a >= b);
        }
        else if ((op == "&&" || op == "||") && e->lhs && e->rhs)
        {
            bool a = false, b = false;
            UIUtils::ParseBoolean(e->lhs->value, a);
            UIUtils::ParseBoolean(e->rhs->value, b);
            UIUtils::FormatBoolean(e->value, op == "&&" ? a && b : a || b);
        }
        else if (op == "!" && e->lhs)
        {
            bool a = false;
            UIUtils::ParseBoolean(e->lhs->value, a);
            UIUtils::FormatBoolean(e->value, !a);
        }
        else if ((op == "+" || op == "-" || op == "*" || op == "/") && e->lhs && e->rhs)
        {
            float a = 0, b = 0;
            UIUtils::ParseFloat(e->lhs->value, a);
            UIUtils::ParseFloat(e->rhs->value, b);
            if (op == "/" && b == 0)
                e->value = "0";
            else
                UIUtils::FormatFloat(e->value, op == "+" ? a + b : op == "-" ? a - b : op == "*" ? a * b : a / b);
        }
        else if (context && e->parent)
        {
            UIString result;
            if (context->GetProperty(UILowerString(e->value), result))
                e->value = UIUnicode::wideToNarrow(result);
        }
        return true;
    }
}

bool UIScriptEngine::Execute(const UIString &script, UIBaseObject *context)
{
    const std::string text = UIUnicode::wideToNarrow(script);
    static std::multimap<UIBaseObject *, std::string> active;
    const auto prior = active.find(context);
    if (prior != active.end() && prior->second == text)
        return false;
    const auto entry = active.emplace(context, text);
    std::vector<Tokens> lines;
    bool success = tokenize(text, lines);
    if (success)
        for (const Tokens &line : lines)
        {
            Expr *tree = nullptr;
            success = build(line, tree);
            if (success)
                success = evaluate(tree, context);
            delete tree;
            if (!success)
                break;
        }
    active.erase(entry);
    return success;
}
