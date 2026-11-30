// Direct3D 9 shader assembler replacing the D3DXAssembleShader statically linked into the original s207_r.dll.
//         Its output was compared byte for byte with the original's over every game "//asm"
//         vertex program and a generated corpus.
// ShaderAssembler.cpp
//
// Pipeline (the D3DX order): C preprocessor (macro array, #include through the handler, #if / #define ...) -> assembler lexer / parser ->
// per-instruction checks (the D3DX assembler stage: D3DXERR_INVALIDDATA) -> end-of-program checks (D3DX's validator: E_FAIL) -> tokens.
// Every encoding and every rule here was observed in the original's output:
//   * no comment tokens, no creator string (flags 0); instruction length bits (24..27) only for shader model 2 and up;
//   * constant registers c0..c8191 are split into the four constant banks (CONST, CONST2, CONST3, CONST4) by index / 2048;
//   * vs_1_1 relative addressing is bit 13 only (implied a0.x); from vs_2_0 on an address token follows (a0 with replicate swizzle, aL .xyzw);
//   * a scalar instruction's source without a swizzle selects .w in vs_1_1 and is an error from vs_2_0 on;
//   * oFog / oPts take no write mask and are encoded with the full mask;
//   * sub is emitted as add with the second source negated;
//   * numbers: decimal (leading 0 = octal), hexadecimal (0x), floats with '.' and/or an exponent (optional '-'), 'f' suffix after a '.'.
// Supported targets: vs_1_0 (assembled as vs_1_1, like D3DX), vs_1_1, vs_2_0, vs_2_x, vs_2_sw.  Pixel shaders and vs_3_0 return E_NOTIMPL.
#include "ShaderAssembler.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ShaderAssembler
{
    namespace
    {
        // ================================================================================================ diagnostics
        struct Diagnostics
        {
            std::string text;
            bool assemblyError = false;      // -> D3DXERR_INVALIDDATA
            bool validationError = false;    // end-of-program checks -> E_FAIL
            bool unsupported = false;        // -> E_NOTIMPL (not a D3DX outcome: a construct this assembler does not implement)
            bool softError = false;          // number truncation (X1002 / X1004): the assembly goes on; INVALIDDATA unless the validator fails it

            void add(int line, const char *kind, const std::string &message)
            {
                text += "(" + std::to_string(line) + "): " + kind + ": " + message + "\n";
            }
            void error(int line, const std::string &message)
            {
                assemblyError = true;
                add(line, "error", message);
            }
            void soft(int line, const std::string &message)
            {
                softError = true;
                add(line, "error", message);
            }
            void validation(int line, const std::string &message)
            {
                validationError = true;
                add(line, "error", message);
            }
            void notImplemented(int line, const std::string &message)
            {
                unsupported = true;
                add(line, "error", "not implemented: " + message);
            }
        };

        // ================================================================================================ preprocessor
        enum PpKind
        {
            PpIdentifier,
            PpNumber,
            PpString,       // "..." or <...> (only meaningful after #include)
            PpPunctuator
        };

        struct PpToken
        {
            PpKind kind;
            std::string text;
            bool space;     // whitespace before the token
        };

        struct MacroDefinition
        {
            bool functionLike = false;
            std::vector<std::string> parameters;
            std::vector<PpToken> body;
        };

        inline bool identStart(char c) { return std::isalpha(static_cast<unsigned char>(c)) || c == '_'; }
        inline bool identChar(char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; }

        // One logical line (backslash-newline spliced, comments replaced by a space) with the physical line it starts on.
        struct LogicalLine
        {
            std::string text;
            int line;
        };

        void splitLogicalLines(const char *text, size_t length, std::vector<LogicalLine> &lines)
        {
            LogicalLine current;
            current.line = 1;
            int physical = 1;
            size_t i = 0;
            auto newline = [&](size_t at) -> size_t {      // length of the newline sequence at `at` (0: none)
                if (at < length && text[at] == '\r')
                    return (at + 1 < length && text[at + 1] == '\n') ? 2 : 1;
                if (at < length && text[at] == '\n')
                    return 1;
                return 0;
            };
            while (i < length)
            {
                const char c = text[i];
                if (c == '\0')
                    break;
                if (c == '\\')
                {
                    const size_t n = newline(i + 1);
                    if (n)
                    {
                        i += 1 + n;
                        ++physical;
                        continue;
                    }
                }
                if (const size_t n = newline(i))
                {
                    lines.push_back(current);
                    current.text.clear();
                    i += n;
                    ++physical;
                    current.line = physical;
                    continue;
                }
                if (c == '/' && i + 1 < length && text[i + 1] == '/')
                {
                    while (i < length && text[i] != '\0' && !newline(i))
                        ++i;
                    continue;
                }
                if (c == '/' && i + 1 < length && text[i + 1] == '*')
                {
                    i += 2;
                    while (i < length && text[i] != '\0' && !(text[i] == '*' && i + 1 < length && text[i + 1] == '/'))
                    {
                        if (const size_t n = newline(i))
                        {
                            i += n;
                            ++physical;
                        }
                        else
                            ++i;
                    }
                    i = (i < length && text[i] != '\0') ? i + 2 : i;
                    current.text += ' ';
                    continue;
                }
                if (c == '"')
                {
                    current.text += c;
                    ++i;
                    while (i < length && text[i] != '"' && text[i] != '\0' && !newline(i))
                        current.text += text[i++];
                    if (i < length && text[i] == '"')
                        current.text += text[i++];
                    continue;
                }
                current.text += c;
                ++i;
            }
            lines.push_back(current);
        }

        void tokenizeLine(const std::string &s, size_t from, std::vector<PpToken> &out)
        {
            size_t i = from;
            bool space = false;
            while (i < s.size())
            {
                const char c = s[i];
                if (c == ' ' || c == '\t' || c == '\f' || c == '\v')
                {
                    space = true;
                    ++i;
                    continue;
                }
                PpToken t;
                t.space = space;
                space = false;
                if (identStart(c))
                {
                    size_t j = i;
                    while (j < s.size() && identChar(s[j]))
                        ++j;
                    t.kind = PpIdentifier;
                    t.text = s.substr(i, j - i);
                    i = j;
                }
                else if (std::isdigit(static_cast<unsigned char>(c)) || (c == '.' && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1]))))
                {
                    size_t j = i + 1;      // pp-number
                    while (j < s.size())
                    {
                        if ((s[j] == '+' || s[j] == '-') && (s[j - 1] == 'e' || s[j - 1] == 'E'))
                            ++j;
                        else if (identChar(s[j]) || s[j] == '.')
                            ++j;
                        else
                            break;
                    }
                    t.kind = PpNumber;
                    t.text = s.substr(i, j - i);
                    i = j;
                }
                else if (c == '\'' && i + 2 < s.size() && s[i + 2] == '\'')
                {
                    t.kind = PpNumber;      // character constant ('a'), meaningful in #if
                    t.text = s.substr(i, 3);
                    i += 3;
                }
                else if (c == '"')
                {
                    size_t j = i + 1;
                    while (j < s.size() && s[j] != '"')
                        ++j;
                    t.kind = PpString;
                    t.text = s.substr(i, (j < s.size() ? j + 1 : j) - i);
                    i = j < s.size() ? j + 1 : j;
                }
                else
                {
                    static const char *const two[] = { "##", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>" };
                    t.kind = PpPunctuator;
                    t.text = std::string(1, c);
                    for (size_t k = 0; k < sizeof(two) / sizeof(two[0]); ++k)
                        if (s.compare(i, 2, two[k]) == 0)
                        {
                            t.text = two[k];
                            break;
                        }
                    i += t.text.size();
                }
                out.push_back(t);
            }
        }

        class Preprocessor
        {
        public:
            Preprocessor(Include *include, Diagnostics &diagnostics) : m_include(include), m_diagnostics(diagnostics) {}

            void predefine(const char *name, const char *definition)
            {
                std::string line = std::string(name) + " " + (definition ? definition : "");
                std::vector<PpToken> tokens;
                tokenizeLine(line, 0, tokens);
                define(tokens, 0);
            }

            void run(const char *text, size_t length, std::string &out) { processFile(text, length, nullptr, 0, out); }

        private:
            struct Conditional
            {
                bool parentActive;
                bool active;
                bool taken;
                bool sawElse;
            };

            void processFile(const char *text, size_t length, const void *parentData, int depth, std::string &out)
            {
                std::vector<LogicalLine> lines;
                splitLogicalLines(text, length, lines);
                std::vector<Conditional> conditionals;
                for (size_t n = 0; n < lines.size(); ++n)
                {
                    const LogicalLine &l = lines[n];
                    const bool active = conditionals.empty() || conditionals.back().active;
                    size_t p = 0;
                    while (p < l.text.size() && (l.text[p] == ' ' || l.text[p] == '\t' || l.text[p] == '\f' || l.text[p] == '\v'))
                        ++p;
                    if (p < l.text.size() && l.text[p] == '#')
                    {
                        std::vector<PpToken> tokens;
                        tokenizeLine(l.text, p + 1, tokens);
                        directive(tokens, l.line, active, conditionals, text, parentData, depth, out);
                        out += '\n';
                        continue;
                    }
                    if (active)
                    {
                        std::vector<PpToken> tokens, expanded;
                        tokenizeLine(l.text, 0, tokens);
                        std::vector<std::string> disabled;
                        expand(tokens, expanded, disabled, l.line);
                        for (size_t i = 0; i < expanded.size(); ++i)
                        {
                            if (expanded[i].space || (i > 0 && needsSeparation(expanded[i - 1], expanded[i])))
                                out += ' ';
                            out += expanded[i].text;
                        }
                    }
                    out += '\n';
                }
                if (!conditionals.empty())
                    m_diagnostics.soft(static_cast<int>(lines.size()), "unexpected end of file");      // X1502
            }

            // two adjacent tokens that would lex as one when written without a space (macro results)
            static bool needsSeparation(const PpToken &a, const PpToken &b)
            {
                const bool aWord = a.kind == PpIdentifier || a.kind == PpNumber;
                const bool bWord = b.kind == PpIdentifier || b.kind == PpNumber;
                return aWord && bWord;
            }

            // Preprocessor errors do not stop D3DX: the output still goes to the assembler (observed: "#if 1 +" before a program without an oPos
            // write ends in the validator's E_FAIL).  A #if / #ifdef whose condition does not parse is dropped (a later #endif is "unexpected").
            void directive(const std::vector<PpToken> &tokens, int line, bool active, std::vector<Conditional> &conditionals, const char *fileText,
                           const void *parentData, int depth, std::string &out)
            {
                (void)parentData;
                if (tokens.empty())
                {
                    if (active)
                        m_diagnostics.soft(line, "syntax error : unexpected end of line");      // a lone '#' (X1500)
                    return;
                }
                const std::string &name = tokens[0].text;
                if (name == "if" || name == "ifdef" || name == "ifndef")
                {
                    Conditional c;
                    c.parentActive = active;
                    c.sawElse = false;
                    bool value = false;
                    if (active)
                    {
                        if (name == "if")
                        {
                            long long v = 0;
                            if (!evaluate(tokens, 1, line, v))
                                return;      // dropped
                            value = v != 0;
                        }
                        else
                        {
                            if (tokens.size() < 2 || tokens[1].kind != PpIdentifier)
                            {
                                m_diagnostics.soft(line, "syntax error : unexpected end of line");
                                return;      // dropped
                            }
                            if (tokens.size() > 2)
                                m_diagnostics.soft(line, "syntax error : unexpected token '" + tokens[2].text + "'");
                            value = (m_macros.count(tokens[1].text) != 0) == (name == "ifdef");
                        }
                    }
                    c.active = active && value;
                    c.taken = c.active;
                    conditionals.push_back(c);
                    return;
                }
                if (name == "elif")
                {
                    if (conditionals.empty() || conditionals.back().sawElse)
                    {
                        m_diagnostics.soft(line, "unexpected #elif");
                        return;
                    }
                    Conditional &c = conditionals.back();
                    if (c.parentActive && !c.taken)
                    {
                        long long v = 0;
                        c.active = evaluate(tokens, 1, line, v) && v != 0;
                        c.taken = c.active;
                    }
                    else
                        c.active = false;
                    return;
                }
                if (name == "else")
                {
                    if (conditionals.empty() || conditionals.back().sawElse)
                    {
                        m_diagnostics.soft(line, "unexpected #else");
                        return;
                    }
                    Conditional &c = conditionals.back();
                    c.sawElse = true;
                    c.active = c.parentActive && !c.taken;
                    c.taken = true;
                    return;
                }
                if (name == "endif")
                {
                    if (conditionals.empty())
                        m_diagnostics.soft(line, "unexpected #endif");
                    else
                        conditionals.pop_back();
                    return;
                }
                if (!active)
                    return;
                if (name == "define")
                {
                    if (tokens.size() < 2 || tokens[1].kind != PpIdentifier)
                    {
                        m_diagnostics.soft(line, "syntax error : unexpected end of line");
                        return;
                    }
                    define(tokens, 1);
                    return;
                }
                if (name == "undef")
                {
                    if (tokens.size() >= 2)
                        m_macros.erase(tokens[1].text);
                    else
                        m_diagnostics.soft(line, "syntax error : unexpected end of line");
                    return;
                }
                if (name == "include")
                {
                    include(tokens, line, fileText, depth, out);
                    return;
                }
                if (name == "error")
                {
                    std::string message;
                    for (size_t i = 1; i < tokens.size(); ++i)
                        message += (i > 1 && tokens[i].space ? " " : "") + tokens[i].text;
                    m_diagnostics.soft(line, message);
                    return;
                }
                if (name == "pragma" || name == "line")
                    return;
                m_diagnostics.soft(line, "invalid preprocessor command '" + name + "'");
            }

            void define(const std::vector<PpToken> &tokens, size_t first)
            {
                if (first >= tokens.size() || tokens[first].kind != PpIdentifier)
                {
                    m_diagnostics.soft(0, "#define requires a macro name");
                    return;
                }
                MacroDefinition m;
                size_t i = first + 1;
                if (i < tokens.size() && tokens[i].text == "(" && !tokens[i].space)
                {
                    m.functionLike = true;
                    ++i;
                    while (i < tokens.size() && tokens[i].text != ")")
                    {
                        if (tokens[i].kind == PpIdentifier)
                            m.parameters.push_back(tokens[i].text);
                        ++i;
                    }
                    ++i;
                }
                for (; i < tokens.size(); ++i)
                    m.body.push_back(tokens[i]);
                if (!m.body.empty())
                    m.body[0].space = false;
                m_macros[tokens[first].text] = m;
            }

            void include(const std::vector<PpToken> &tokens, int line, const char *fileText, int depth, std::string &out)
            {
                std::string fileName;
                unsigned type = 0;
                if (tokens.size() >= 2 && tokens[1].kind == PpString && tokens[1].text.size() >= 2)
                    fileName = tokens[1].text.substr(1, tokens[1].text.size() - 2);
                else if (tokens.size() >= 2 && tokens[1].text == "<")
                {
                    type = 1;
                    for (size_t i = 2; i < tokens.size() && tokens[i].text != ">"; ++i)
                        fileName += (tokens[i].space && !fileName.empty() ? " " : "") + tokens[i].text;
                }
                else
                {
                    m_diagnostics.soft(line, "syntax error : unexpected end of line");
                    return;
                }
                if (depth >= 32)
                {
                    m_diagnostics.soft(line, "#include nested too deeply");
                    return;
                }
                const void *data = nullptr;
                unsigned bytes = 0;
                if (!m_include || m_include->Open(type, fileName.c_str(), depth == 0 ? nullptr : fileText, &data, &bytes) < 0 || !data)
                {
                    m_diagnostics.error(line, "failed to open source file: '" + fileName + "'");      // X1507 (stops the assembly, unlike the other preprocessor errors: observed)
                    return;
                }
                processFile(static_cast<const char *>(data), bytes, depth == 0 ? nullptr : fileText, depth + 1, out);
                m_include->Close(data);
            }

            bool isDisabled(const std::vector<std::string> &disabled, const std::string &name) const
            {
                for (size_t i = 0; i < disabled.size(); ++i)
                    if (disabled[i] == name)
                        return true;
                return false;
            }

            static void paste(std::vector<PpToken> &tokens)
            {
                for (size_t i = 0; i < tokens.size(); ++i)
                {
                    if (tokens[i].kind == PpPunctuator && tokens[i].text == "##" && i > 0 && i + 1 < tokens.size())
                    {
                        PpToken joined = tokens[i - 1];
                        joined.text += tokens[i + 1].text;
                        if (tokens[i - 1].kind == PpIdentifier || tokens[i - 1].kind == PpNumber)
                            joined.kind = tokens[i - 1].kind;
                        tokens.erase(tokens.begin() + static_cast<std::ptrdiff_t>(i - 1), tokens.begin() + static_cast<std::ptrdiff_t>(i + 2));
                        tokens.insert(tokens.begin() + static_cast<std::ptrdiff_t>(i - 1), joined);
                        --i;
                    }
                }
            }

            void expand(const std::vector<PpToken> &in, std::vector<PpToken> &out, std::vector<std::string> &disabled, int line)
            {
                size_t i = 0;
                while (i < in.size())
                {
                    const PpToken &t = in[i];
                    if (t.kind == PpIdentifier && !isDisabled(disabled, t.text))
                    {
                        std::map<std::string, MacroDefinition>::const_iterator found = m_macros.find(t.text);
                        if (found != m_macros.end())
                        {
                            const MacroDefinition &m = found->second;
                            std::vector<PpToken> body;
                            size_t next = i + 1;
                            if (!m.functionLike)
                            {
                                body = m.body;
                                paste(body);
                            }
                            else
                            {
                                if (next >= in.size() || in[next].text != "(")
                                {
                                    out.push_back(t);
                                    ++i;
                                    continue;
                                }
                                std::vector<std::vector<PpToken>> arguments(1);
                                int nesting = 0;
                                ++next;
                                bool closed = false;
                                for (; next < in.size(); ++next)
                                {
                                    const std::string &x = in[next].text;
                                    if (in[next].kind == PpPunctuator && x == "(")
                                        ++nesting;
                                    else if (in[next].kind == PpPunctuator && x == ")")
                                    {
                                        if (nesting == 0)
                                        {
                                            closed = true;
                                            ++next;
                                            break;
                                        }
                                        --nesting;
                                    }
                                    else if (in[next].kind == PpPunctuator && x == "," && nesting == 0)
                                    {
                                        arguments.push_back(std::vector<PpToken>());
                                        continue;
                                    }
                                    arguments.back().push_back(in[next]);
                                }
                                if (m.parameters.empty() && arguments.size() == 1 && arguments[0].empty())
                                    arguments.clear();
                                if (!closed || arguments.size() != m.parameters.size())
                                {
                                    // X1516 / X1517: the name stays unexpanded (observed: "invalid register 'A'" follows)
                                    m_diagnostics.soft(line, (!closed ? "unexpected end of line in macro '" : arguments.size() < m.parameters.size() ? "not enough actual parameters for macro '"
                                                                                                                                              : "too many actual parameters for macro '") +
                                                                 t.text + "'");
                                    out.push_back(t);
                                    ++i;
                                    continue;
                                }
                                for (size_t b = 0; b < m.body.size(); ++b)
                                {
                                    const PpToken &bt = m.body[b];
                                    if (bt.kind == PpPunctuator && bt.text == "#" && b + 1 < m.body.size())
                                    {
                                        const int p = parameterIndex(m, m.body[b + 1].text);
                                        if (p >= 0)
                                        {
                                            PpToken s;
                                            s.kind = PpString;
                                            s.space = bt.space;
                                            s.text = "\"";
                                            if (static_cast<size_t>(p) < arguments.size())
                                                for (size_t a = 0; a < arguments[static_cast<size_t>(p)].size(); ++a)
                                                    s.text += (a > 0 && arguments[static_cast<size_t>(p)][a].space ? " " : "") + arguments[static_cast<size_t>(p)][a].text;
                                            s.text += "\"";
                                            body.push_back(s);
                                            ++b;
                                            continue;
                                        }
                                    }
                                    const int p = bt.kind == PpIdentifier ? parameterIndex(m, bt.text) : -1;
                                    if (p < 0 || static_cast<size_t>(p) >= arguments.size())
                                    {
                                        body.push_back(bt);
                                        continue;
                                    }
                                    const bool pasted = (b > 0 && m.body[b - 1].text == "##") || (b + 1 < m.body.size() && m.body[b + 1].text == "##");
                                    std::vector<PpToken> argument = arguments[static_cast<size_t>(p)];
                                    if (!pasted)
                                    {
                                        std::vector<PpToken> expandedArgument;
                                        expand(argument, expandedArgument, disabled, line);
                                        argument.swap(expandedArgument);
                                    }
                                    for (size_t a = 0; a < argument.size(); ++a)
                                    {
                                        PpToken at = argument[a];
                                        if (a == 0)
                                            at.space = bt.space;
                                        body.push_back(at);
                                    }
                                }
                                paste(body);
                            }
                            disabled.push_back(t.text);
                            std::vector<PpToken> result;
                            expand(body, result, disabled, line);
                            disabled.pop_back();
                            if (!result.empty())
                                result[0].space = t.space;
                            out.insert(out.end(), result.begin(), result.end());
                            i = next;
                            continue;
                        }
                    }
                    out.push_back(t);
                    ++i;
                }
            }

            static int parameterIndex(const MacroDefinition &m, const std::string &name)
            {
                for (size_t i = 0; i < m.parameters.size(); ++i)
                    if (m.parameters[i] == name)
                        return static_cast<int>(i);
                return -1;
            }

            // ---- #if expressions
            // false: the expression does not parse (the directive is dropped)
            bool evaluate(const std::vector<PpToken> &tokens, size_t first, int line, long long &value)
            {
                std::vector<PpToken> pre;
                for (size_t i = first; i < tokens.size(); ++i)
                {
                    if (tokens[i].kind == PpIdentifier && tokens[i].text == "defined")
                    {
                        // only defined(NAME) (observed: "defined X" is a syntax error)
                        if (i + 3 >= tokens.size() || tokens[i + 1].text != "(" || tokens[i + 2].kind != PpIdentifier || tokens[i + 3].text != ")")
                        {
                            m_diagnostics.soft(line, "syntax error : unexpected token after 'defined'");
                            return false;
                        }
                        PpToken v;
                        v.kind = PpNumber;
                        v.space = tokens[i].space;
                        v.text = m_macros.count(tokens[i + 2].text) ? "1" : "0";
                        pre.push_back(v);
                        i += 3;
                        continue;
                    }
                    pre.push_back(tokens[i]);
                }
                std::vector<PpToken> expanded;
                std::vector<std::string> disabled;
                expand(pre, expanded, disabled, line);
                m_expr = &expanded;
                m_pos = 0;
                m_exprError = false;
                m_divisionByZero = false;
                if (expanded.empty())
                {
                    m_diagnostics.soft(line, "syntax error : unexpected end of line");
                    return false;
                }
                value = conditional();
                if (m_pos != expanded.size() || m_exprError)
                {
                    m_diagnostics.soft(line, m_divisionByZero ? "division by zero in preprocessor expression" : "syntax error in a preprocessor expression");
                    return false;
                }
                return true;
            }

            const PpToken *peek() const { return m_pos < m_expr->size() ? &(*m_expr)[m_pos] : nullptr; }
            bool accept(const char *op)
            {
                const PpToken *t = peek();
                if (t && t->kind == PpPunctuator && t->text == op)
                {
                    ++m_pos;
                    return true;
                }
                return false;
            }
            long long conditional()
            {
                const long long c = binary(0);
                if (accept("?"))
                {
                    const long long a = conditional();
                    if (!accept(":"))
                        m_exprError = true;
                    const long long b = conditional();
                    return c ? a : b;
                }
                return c;
            }
            long long binary(int level)
            {
                static const char *const ops[][4] = {
                    { "||", nullptr, nullptr, nullptr }, { "&&", nullptr, nullptr, nullptr }, { "|", nullptr, nullptr, nullptr }, { "^", nullptr, nullptr, nullptr },
                    { "&", nullptr, nullptr, nullptr },  { "==", "!=", nullptr, nullptr },     { "<", ">", "<=", ">=" },         { "<<", ">>", nullptr, nullptr },
                    { "+", "-", nullptr, nullptr },      { "*", "/", "%", nullptr },
                };
                const int levels = static_cast<int>(sizeof(ops) / sizeof(ops[0]));
                if (level >= levels)
                    return unary();
                long long left = binary(level + 1);
                for (;;)
                {
                    const PpToken *t = peek();
                    int which = -1;
                    for (int k = 0; t && t->kind == PpPunctuator && k < 4 && ops[level][k]; ++k)
                        if (t->text == ops[level][k])
                            which = k;
                    if (which < 0)
                        return left;
                    const std::string op = t->text;
                    ++m_pos;
                    const long long right = binary(level + 1);
                    if (op == "||") left = (left || right) ? 1 : 0;
                    else if (op == "&&") left = (left && right) ? 1 : 0;
                    else if (op == "|") left |= right;
                    else if (op == "^") left ^= right;
                    else if (op == "&") left &= right;
                    else if (op == "==") left = left == right;
                    else if (op == "!=") left = left != right;
                    else if (op == "<") left = left < right;
                    else if (op == ">") left = left > right;
                    else if (op == "<=") left = left <= right;
                    else if (op == ">=") left = left >= right;
                    else if (op == "<<") left = left << (right & 63);
                    else if (op == ">>") left = left >> (right & 63);
                    else if (op == "+") left += right;
                    else if (op == "-") left -= right;
                    else if (op == "*") left *= right;
                    else if (op == "/" || op == "%")
                    {
                        if (right == 0)
                        {
                            m_exprError = true;
                            m_divisionByZero = true;
                            return 0;
                        }
                        left = op == "/" ? left / right : left % right;
                    }
                }
            }
            long long unary()
            {
                if (accept("!")) return unary() ? 0 : 1;
                if (accept("~")) return ~unary();
                if (accept("-")) return -unary();
                if (accept("+")) return unary();
                if (accept("("))
                {
                    const long long v = conditional();
                    if (!accept(")"))
                        m_exprError = true;
                    return v;
                }
                const PpToken *t = peek();
                if (!t)
                {
                    m_exprError = true;
                    return 0;
                }
                ++m_pos;
                if (t->kind == PpIdentifier)
                {
                    if (peek() && peek()->kind == PpPunctuator && peek()->text == "(")
                        m_exprError = true;      // an undefined function-like name (observed: "#if FOO(1)" is a syntax error)
                    return 0;
                }
                if (t->kind == PpNumber && t->text.size() >= 3 && t->text[0] == '\'')
                    return static_cast<long long>(static_cast<unsigned char>(t->text[1]));      // 'a'
                if (t->kind == PpNumber)
                {
                    const char *s = t->text.c_str();
                    char *end = nullptr;
                    const long long v = static_cast<long long>(std::strtoull(s, &end, 0));
                    while (*end == 'u' || *end == 'U' || *end == 'l' || *end == 'L')
                        ++end;
                    if (*end != '\0')
                        m_exprError = true;
                    return v;
                }
                m_exprError = true;
                return 0;
            }

            Include *m_include;
            Diagnostics &m_diagnostics;
            std::map<std::string, MacroDefinition> m_macros;
            const std::vector<PpToken> *m_expr = nullptr;
            size_t m_pos = 0;
            bool m_exprError = false;
            bool m_divisionByZero = false;
        };

        // ================================================================================================ assembler lexer
        enum TokenKind
        {
            TkIdentifier,
            TkNumber,
            TkPunctuator,
            TkEnd
        };

        struct Token
        {
            TokenKind kind;
            std::string text;
            int line;
            // numbers
            double value;
            bool integer;      // no '.', no exponent, no 'f' suffix (register offsets, defi, version digits)
        };

        void lexAssembly(const std::string &s, std::vector<Token> &out, Diagnostics &d)
        {
            size_t i = 0;
            int line = 1;
            while (i < s.size())
            {
                const char c = s[i];
                if (c == '\n')
                {
                    ++line;
                    ++i;
                    continue;
                }
                if (c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v')
                {
                    ++i;
                    continue;
                }
                if (c == ';' || (c == '/' && i + 1 < s.size() && s[i + 1] == '/'))
                {
                    while (i < s.size() && s[i] != '\n')
                        ++i;
                    continue;
                }
                Token t;
                t.line = line;
                t.value = 0;
                t.integer = false;
                if (identStart(c))
                {
                    size_t j = i;
                    while (j < s.size() && identChar(s[j]))
                        ++j;
                    t.kind = TkIdentifier;
                    t.text = s.substr(i, j - i);
                    i = j;
                }
                else if (std::isdigit(static_cast<unsigned char>(c)) || (c == '.' && i + 1 < s.size() && std::isdigit(static_cast<unsigned char>(s[i + 1]))))
                {
                    // Number forms (observed): 0x<hex> (lower-case x only), integers (a leading 0 means octal: "017" = 15, "08" = "0" "8"),
                    // floats: digits with a '.' and/or an exponent "e"/"E" with an optional '-' (never '+'); an 'f' / 'F' suffix only after a '.'.
                    // Integers wider than 32 bits are errors that do not stop the assembly (X1004 / X1002).
                    size_t j = i;
                    t.kind = TkNumber;
                    auto digit = [&s](size_t k) { return k < s.size() && std::isdigit(static_cast<unsigned char>(s[k])); };
                    if (c == '0' && j + 2 < s.size() && s[j + 1] == 'x' && std::isxdigit(static_cast<unsigned char>(s[j + 2])))
                    {
                        j += 2;
                        while (j < s.size() && std::isxdigit(static_cast<unsigned char>(s[j])))
                            ++j;
                        t.text = s.substr(i, j - i);
                        unsigned long long v = 0;
                        bool overflow = false;
                        for (size_t k = i + 2; k < j; ++k)
                        {
                            const char h = s[k];
                            v = v * 16 + static_cast<unsigned>(std::isdigit(static_cast<unsigned char>(h)) ? h - '0' : (std::tolower(static_cast<unsigned char>(h)) - 'a' + 10));
                            overflow = overflow || v > 0xffffffffull;
                        }
                        if (overflow)
                            d.soft(line, "hex value truncated to 32bits");
                        t.value = static_cast<double>(static_cast<uint32_t>(v));
                        t.integer = true;
                    }
                    else
                    {
                        bool dot = false;
                        while (digit(j))
                            ++j;
                        if (j < s.size() && s[j] == '.')
                        {
                            dot = true;
                            ++j;
                            while (digit(j))
                                ++j;
                        }
                        bool exponent = false;
                        if (j < s.size() && (s[j] == 'e' || s[j] == 'E'))
                        {
                            size_t k = j + 1;
                            if (k < s.size() && s[k] == '-')
                                ++k;
                            if (digit(k))
                            {
                                while (digit(k))
                                    ++k;
                                j = k;
                                exponent = true;
                            }
                        }
                        if (dot || exponent)
                        {
                            t.text = s.substr(i, j - i);
                            t.value = static_cast<double>(static_cast<float>(std::strtod(t.text.c_str(), nullptr)));
                            t.integer = false;
                            if (dot && j < s.size() && (s[j] == 'f' || s[j] == 'F'))
                                ++j;
                        }
                        else
                        {
                            const bool octal = c == '0';
                            if (octal)
                            {
                                j = i + 1;
                                while (j < s.size() && s[j] >= '0' && s[j] <= '7')
                                    ++j;
                            }
                            t.text = s.substr(i, j - i);
                            unsigned long long v = 0;
                            bool overflow = false;
                            for (size_t k = i; k < j; ++k)
                            {
                                v = v * (octal ? 8u : 10u) + static_cast<unsigned>(s[k] - '0');
                                overflow = overflow || v > 0xffffffffull;
                                if (overflow)
                                    v = 0x100000000ull;
                            }
                            if (overflow)
                                d.soft(line, octal ? "octal value truncated to 32bits" : "decimal value truncated to 32bits");
                            t.value = static_cast<double>(static_cast<uint32_t>(v & 0xffffffffull));
                            t.integer = true;
                        }
                    }
                    i = j;
                }
                else
                {
                    t.kind = TkPunctuator;
                    t.text = std::string(1, c);
                    ++i;
                }
                out.push_back(t);
            }
            Token end;
            end.kind = TkEnd;
            end.line = line;
            end.value = 0;
            end.integer = false;
            out.push_back(end);
        }

        // ================================================================================================ token encoding
        enum RegisterType
        {
            RtTemp = 0,
            RtInput = 1,
            RtConst = 2,
            RtAddress = 3,      // vs: a0 (ps: t#)
            RtRastOut = 4,      // oPos 0, oFog 1, oPts 2
            RtAttrOut = 5,      // oD#
            RtTexCrdOut = 6,    // oT#
            RtConstInt = 7,
            RtColorOut = 8,
            RtDepthOut = 9,
            RtSampler = 10,
            RtConst2 = 11,
            RtConst3 = 12,
            RtConst4 = 13,
            RtConstBool = 14,
            RtLoop = 15,
            RtLabel = 18,
            RtPredicate = 19
        };

        inline uint32_t registerBits(int type, unsigned index)
        {
            return (index & 0x7ffu) | ((static_cast<uint32_t>(type) & 7u) << 28) | ((static_cast<uint32_t>(type) & 0x18u) << 8);
        }

        enum Opcode
        {
            OpNop = 0, OpMov = 1, OpAdd = 2, OpSub = 3, OpMad = 4, OpMul = 5, OpRcp = 6, OpRsq = 7, OpDp3 = 8, OpDp4 = 9, OpMin = 10, OpMax = 11,
            OpSlt = 12, OpSge = 13, OpExp = 14, OpLog = 15, OpLit = 16, OpDst = 17, OpLrp = 18, OpFrc = 19, OpM4x4 = 20, OpM4x3 = 21, OpM3x4 = 22,
            OpM3x3 = 23, OpM3x2 = 24, OpCall = 25, OpCallnz = 26, OpLoop = 27, OpRet = 28, OpEndloop = 29, OpLabel = 30, OpDcl = 31, OpPow = 32,
            OpCrs = 33, OpSgn = 34, OpAbs = 35, OpNrm = 36, OpSincos = 37, OpRep = 38, OpEndrep = 39, OpIf = 40, OpIfc = 41, OpElse = 42,
            OpEndif = 43, OpBreak = 44, OpBreakc = 45, OpMova = 46, OpDefb = 47, OpDefi = 48, OpExpp = 78, OpLogp = 79, OpDef = 81, OpSetp = 94,
            OpBreakp = 96
        };

        // how the validator derives the source components an instruction reads
        enum ReadKind
        {
            RkPerComponent,   // dest component i reads swizzle[i]
            RkDp3,            // swizzle[0..2]
            RkDp4,            // swizzle[0..3]
            RkScalar,         // swizzle[0] (replicate)
            RkMatrix,         // src0: rows of the matrix product, src1..: matrix registers
            RkLit,            // x, y, w
            RkDst,            // src0: y z, src1: y w
            RkXyz,            // crs, nrm
            RkSincos,         // src0 replicate, src1 / src2 all
            RkNone
        };

        struct OpcodeInfo
        {
            const char *name;
            int opcode;
            int destinations;     // 0 / 1
            int sources;
            int minimumVersion;   // 0x101 vs_1_1, 0x200 vs_2_0, 0x201 vs_2_x
            ReadKind read;
            int slots11;          // instruction slots in vs_1_1
            int slots20;          // instruction slots from vs_2_0 on
        };

        const OpcodeInfo kOpcodes[] = {
            { "nop", OpNop, 0, 0, 0x101, RkNone, 1, 1 },
            { "mov", OpMov, 1, 1, 0x101, RkPerComponent, 1, 1 },
            { "add", OpAdd, 1, 2, 0x101, RkPerComponent, 1, 1 },
            { "sub", OpSub, 1, 2, 0x101, RkPerComponent, 1, 1 },
            { "mad", OpMad, 1, 3, 0x101, RkPerComponent, 1, 1 },
            { "mul", OpMul, 1, 2, 0x101, RkPerComponent, 1, 1 },
            { "rcp", OpRcp, 1, 1, 0x101, RkScalar, 1, 1 },
            { "rsq", OpRsq, 1, 1, 0x101, RkScalar, 1, 1 },
            { "dp3", OpDp3, 1, 2, 0x101, RkDp3, 1, 1 },
            { "dp4", OpDp4, 1, 2, 0x101, RkDp4, 1, 1 },
            { "min", OpMin, 1, 2, 0x101, RkPerComponent, 1, 1 },
            { "max", OpMax, 1, 2, 0x101, RkPerComponent, 1, 1 },
            { "slt", OpSlt, 1, 2, 0x101, RkPerComponent, 1, 1 },
            { "sge", OpSge, 1, 2, 0x101, RkPerComponent, 1, 1 },
            { "exp", OpExp, 1, 1, 0x101, RkScalar, 10, 1 },
            { "log", OpLog, 1, 1, 0x101, RkScalar, 10, 1 },
            { "lit", OpLit, 1, 1, 0x101, RkLit, 3, 3 },
            { "dst", OpDst, 1, 2, 0x101, RkDst, 1, 1 },
            { "lrp", OpLrp, 1, 3, 0x200, RkPerComponent, 2, 2 },
            { "frc", OpFrc, 1, 1, 0x101, RkPerComponent, 3, 1 },
            { "m4x4", OpM4x4, 1, 2, 0x101, RkMatrix, 4, 4 },
            { "m4x3", OpM4x3, 1, 2, 0x101, RkMatrix, 3, 3 },
            { "m3x4", OpM3x4, 1, 2, 0x101, RkMatrix, 4, 4 },
            { "m3x3", OpM3x3, 1, 2, 0x101, RkMatrix, 3, 3 },
            { "m3x2", OpM3x2, 1, 2, 0x101, RkMatrix, 2, 2 },
            { "call", OpCall, 0, 1, 0x200, RkNone, 2, 2 },
            { "callnz", OpCallnz, 0, 2, 0x200, RkNone, 3, 3 },
            { "loop", OpLoop, 0, 2, 0x200, RkNone, 3, 3 },
            { "ret", OpRet, 0, 0, 0x200, RkNone, 1, 1 },
            { "endloop", OpEndloop, 0, 0, 0x200, RkNone, 2, 2 },
            { "label", OpLabel, 0, 1, 0x200, RkNone, 0, 0 },
            { "pow", OpPow, 1, 2, 0x200, RkScalar, 3, 3 },
            { "crs", OpCrs, 1, 2, 0x200, RkXyz, 2, 2 },
            { "sgn", OpSgn, 1, 3, 0x200, RkPerComponent, 3, 3 },
            { "abs", OpAbs, 1, 1, 0x200, RkPerComponent, 1, 1 },
            { "nrm", OpNrm, 1, 1, 0x200, RkXyz, 3, 3 },
            { "sincos", OpSincos, 1, 3, 0x200, RkSincos, 8, 8 },
            { "rep", OpRep, 0, 1, 0x200, RkNone, 3, 3 },
            { "endrep", OpEndrep, 0, 0, 0x200, RkNone, 2, 2 },
            { "if", OpIf, 0, 1, 0x200, RkNone, 3, 3 },
            { "else", OpElse, 0, 0, 0x200, RkNone, 1, 1 },
            { "endif", OpEndif, 0, 0, 0x200, RkNone, 1, 1 },
            { "break", OpBreak, 0, 0, 0x201, RkNone, 1, 1 },
            { "breakp", OpBreakp, 0, 1, 0x201, RkNone, 3, 3 },
            { "mova", OpMova, 1, 1, 0x200, RkPerComponent, 1, 1 },
            { "expp", OpExpp, 1, 1, 0x101, RkScalar, 1, 1 },
            { "logp", OpLogp, 1, 1, 0x101, RkScalar, 1, 1 },
        };

        const OpcodeInfo *findOpcode(const std::string &name)
        {
            for (size_t i = 0; i < sizeof(kOpcodes) / sizeof(kOpcodes[0]); ++i)
                if (name == kOpcodes[i].name)
                    return &kOpcodes[i];
            return nullptr;
        }

        // comparison suffixes (D3DSPC_*)
        int comparisonCode(const std::string &s)
        {
            static const char *const names[] = { "gt", "eq", "ge", "lt", "ne", "le" };
            for (int i = 0; i < 6; ++i)
                if (s == names[i])
                    return i + 1;
            return 0;
        }

        // dcl usages (D3DDECLUSAGE_*)
        const char *const kUsages[] = { "position", "blendweight", "blendindices", "normal", "psize", "texcoord", "tangent", "binormal",
                                        "tessfactor", "positiont", "color", "fog", "depth", "sample" };

        // ================================================================================================ parsed program
        struct Operand
        {
            int type = -1;
            unsigned index = 0;
            unsigned mask = 0xf;           // destination write mask
            bool maskGiven = false;
            unsigned swizzle = 0xe4;       // source swizzle
            bool swizzleGiven = false;
            unsigned modifier = 0;         // source modifier (1 = negate)
            bool relative = false;
            int relativeType = RtAddress;  // a0 / aL
            unsigned relativeComponent = 0;
            bool relativeComponentGiven = false;
            int line = 0;
        };

        struct Instruction
        {
            const OpcodeInfo *info = nullptr;
            int opcode = 0;
            unsigned control = 0;          // bits 16..23
            bool predicated = false;
            Operand predicate;
            std::vector<Operand> operands; // destination first
            std::vector<uint32_t> immediate;   // def / defi / defb values, dcl usage token
            bool declaration = false;      // dcl / def / defi / defb
            int line = 0;
        };

        struct Program
        {
            bool pixel = false;
            int major = 0;
            int minor = 0;
            unsigned version = 0;          // 0x101, 0x200, 0x201, 0x2ff (2_sw)
            std::vector<Instruction> instructions;
        };

        // ================================================================================================ parser
        class Parser
        {
        public:
            Parser(const std::vector<Token> &tokens, Diagnostics &d) : m_tokens(tokens), m_diagnostics(d) {}

            bool parse(Program &program)
            {
                if (!parseVersion(program))
                    return false;
                m_program = &program;
                while (cur().kind != TkEnd)
                {
                    const size_t before = m_position;
                    if (!parseInstruction(program))
                    {
                        // resynchronise at the next line
                        const int line = m_tokens[before].line;
                        if (m_position == before)
                            ++m_position;
                        while (cur().kind != TkEnd && cur().line == line)
                            ++m_position;
                    }
                }
                return true;
            }

        private:
            const Token &cur() const { return m_tokens[m_position]; }
            const Token &at(size_t k) const { return m_tokens[std::min(m_position + k, m_tokens.size() - 1)]; }
            bool isPunct(const char *p) const { return cur().kind == TkPunctuator && cur().text == p; }
            bool acceptPunct(const char *p)
            {
                if (isPunct(p))
                {
                    ++m_position;
                    return true;
                }
                return false;
            }
            void unexpected()
            {
                m_diagnostics.error(cur().line, cur().kind == TkEnd ? std::string("syntax error : unexpected end of file") : "syntax error : unexpected token '" + cur().text + "'");
            }

            bool parseVersion(Program &p)
            {
                const Token &t = cur();
                std::string kind, major, minor;
                if (t.kind == TkIdentifier && (t.text.compare(0, 3, "vs_") == 0 || t.text.compare(0, 3, "ps_") == 0))
                {
                    // vs_1_1, vs_2_x, vs_2_sw (one identifier)
                    kind = t.text.substr(0, 2);
                    const size_t second = t.text.find('_', 3);
                    if (second != std::string::npos)
                    {
                        major = t.text.substr(3, second - 3);
                        minor = t.text.substr(second + 1);
                    }
                    ++m_position;
                }
                else if (t.kind == TkIdentifier && (t.text == "vs" || t.text == "ps") && at(1).kind == TkNumber && at(1).text.size() >= 2 &&
                         at(1).text[0] == '.')
                {
                    // vs.1.1 (lexed as "vs" ".1" ".1") / vs.2.x (".2" "." "x")
                    kind = t.text;
                    major = at(1).text.substr(1);
                    m_position += 2;
                    if (cur().kind == TkNumber && cur().text.size() >= 2 && cur().text[0] == '.')
                    {
                        minor = cur().text.substr(1);
                        ++m_position;
                    }
                    else if (isPunct(".") && at(1).kind == TkIdentifier)
                    {
                        minor = at(1).text;
                        m_position += 2;
                    }
                }
                if (kind.empty() || major.size() != 1 || minor.empty())
                {
                    m_diagnostics.error(t.line, "shader version expected");
                    return false;
                }
                p.pixel = kind == "ps";
                p.major = major[0] - '0';
                if (minor == "x")
                    p.minor = 1;
                else if (minor == "sw")
                    p.minor = 0xff;
                else if (minor.size() == 1 && std::isdigit(static_cast<unsigned char>(minor[0])))
                    p.minor = minor[0] - '0';
                else
                {
                    m_diagnostics.error(t.line, "shader version expected");
                    return false;
                }
                // the versions D3DX knows (others: "shader version expected", X2001): vs_1_0 vs_1_1 vs_2_0 vs_2_x vs_2_sw vs_3_0 vs_3_sw,
                // ps_1_1..ps_1_4 ps_2_0 ps_2_x ps_2_sw ps_3_0 ps_3_sw
                const bool digit = minor.size() == 1 && std::isdigit(static_cast<unsigned char>(minor[0]));
                bool known;
                if (!p.pixel)
                    known = (p.major == 1 && digit && p.minor <= 1) || ((p.major == 2 || p.major == 3) && ((digit && p.minor == 0) || minor == "sw")) ||
                            (p.major == 2 && minor == "x");
                else
                    known = (p.major == 1 && digit && p.minor >= 1 && p.minor <= 4) || ((p.major == 2 || p.major == 3) && ((digit && p.minor == 0) || minor == "sw")) ||
                            (p.major == 2 && minor == "x");
                if (!known)
                {
                    m_diagnostics.error(t.line, "shader version expected");
                    return false;
                }
                if (p.pixel || p.major == 3)
                {
                    m_diagnostics.notImplemented(t.line, std::string(kind) + "_" + major + "_" + minor + " is not implemented by this assembler");
                    return false;
                }
                if (p.major == 1 && p.minor == 0)
                {
                    m_diagnostics.add(t.line, "warning", "vs_1_0 is no longer supported; using vs_1_1");
                    p.minor = 1;
                }
                p.version = static_cast<unsigned>(p.major << 8) | static_cast<unsigned>(p.minor);
                return true;
            }

            unsigned versionLevel() const      // 0x101, 0x200, 0x201 (2_x and 2_sw)
            {
                if (m_program->major == 1)
                    return 0x101;
                return m_program->minor == 0 ? 0x200u : 0x201u;
            }

            bool parseInstruction(Program &p)
            {
                Instruction in;
                in.line = cur().line;
                if (isPunct("("))
                {
                    if (versionLevel() < 0x201)
                    {
                        unexpected();
                        return false;
                    }
                    ++m_position;
                    Operand pr;
                    pr.line = cur().line;
                    if (acceptPunct("!"))
                        pr.modifier = 13;      // D3DSPSM_NOT
                    if (!parseRegister(pr, false) || pr.type != RtPredicate)
                    {
                        if (pr.type != RtPredicate && pr.type >= 0)
                            m_diagnostics.error(pr.line, "predicate register expected");
                        return false;
                    }
                    if (!parseSwizzle(pr))
                        return false;
                    if (!acceptPunct(")"))
                    {
                        unexpected();
                        return false;
                    }
                    in.predicated = true;
                    in.predicate = pr;
                }
                if (cur().kind != TkIdentifier)
                {
                    unexpected();
                    return false;
                }
                const std::string mnemonic = cur().text;
                const int mnemonicLine = cur().line;
                ++m_position;

                // declarations
                if (mnemonic == "def" || mnemonic == "defi" || mnemonic == "defb")
                    return parseDef(p, in, mnemonic);
                if (mnemonic.compare(0, 3, "dcl") == 0)
                    return parseDcl(p, in, mnemonic, mnemonicLine);

                std::string base = mnemonic;
                std::string suffix;
                const size_t underscore = mnemonic.find('_');
                if (underscore != std::string::npos)
                {
                    base = mnemonic.substr(0, underscore);
                    suffix = mnemonic.substr(underscore + 1);
                }
                const OpcodeInfo *info = nullptr;
                int comparison = 0;
                if (!suffix.empty() && (base == "if" || base == "break" || base == "setp") && (comparison = comparisonCode(suffix)) != 0)
                {
                    static const OpcodeInfo ifc = { "if_comp", OpIfc, 0, 2, 0x201, RkScalar, 3, 3 };
                    static const OpcodeInfo breakc = { "break_comp", OpBreakc, 0, 2, 0x201, RkScalar, 3, 3 };
                    static const OpcodeInfo setp = { "setp_comp", OpSetp, 1, 2, 0x201, RkPerComponent, 1, 1 };
                    info = base == "if" ? &ifc : base == "break" ? &breakc : &setp;
                }
                else if (suffix.empty())
                    info = findOpcode(base);
                if (!info || versionLevel() < static_cast<unsigned>(info->minimumVersion))
                {
                    m_diagnostics.error(mnemonicLine, "syntax error : unexpected token '" + mnemonic + "'");
                    if (!suffix.empty() || info)
                        m_diagnostics.error(mnemonicLine, "invalid instruction modifiers '" + mnemonic + "'");
                    return false;
                }
                in.info = info;
                in.opcode = info->opcode;
                in.control = static_cast<unsigned>(comparison);
                // if b# / if p0.x, callnz l#, b# / p0.x: the same mnemonic, the operand decides
                for (int k = 0; k < info->destinations + info->sources; ++k)
                {
                    if (k > 0 && !acceptPunct(","))
                    {
                        unexpected();
                        return false;
                    }
                    Operand o;
                    o.line = cur().line;
                    const bool destination = k < info->destinations;
                    if (destination ? !parseDestination(o) : !parseSource(o))
                        return false;
                    in.operands.push_back(o);
                }
                // matrix instructions without a write mask write the rows they compute (observed: m3x2 r1 -> .xy, m3x3 / m4x3 r1 -> .xyz)
                if (!in.operands.empty() && !in.operands[0].maskGiven)
                {
                    if (in.opcode == OpM3x2)
                        in.operands[0].mask = 0x3;
                    else if (in.opcode == OpM3x3 || in.opcode == OpM4x3)
                        in.operands[0].mask = 0x7;
                }
                p.instructions.push_back(in);
                return true;
            }

            bool parseDef(Program &p, Instruction &in, const std::string &mnemonic)
            {
                in.declaration = true;
                in.opcode = mnemonic == "def" ? OpDef : mnemonic == "defi" ? OpDefi : OpDefb;
                if (in.opcode != OpDef && versionLevel() < 0x200)
                {
                    m_diagnostics.error(in.line, "syntax error : unexpected token '" + mnemonic + "'");
                    return false;
                }
                Operand o;
                o.line = cur().line;
                if (!parseRegister(o, in.opcode == OpDef))      // def c[2], ... is accepted (observed)
                    return false;
                const int wanted = in.opcode == OpDef ? RtConst : in.opcode == OpDefi ? RtConstInt : RtConstBool;
                const bool constBank = o.type == RtConst || o.type == RtConst2 || o.type == RtConst3 || o.type == RtConst4;
                if (!(in.opcode == OpDef ? constBank : o.type == wanted))
                {
                    m_diagnostics.error(o.line, "invalid register for " + mnemonic);
                    return false;
                }
                in.operands.push_back(o);
                const int count = in.opcode == OpDefb ? 1 : 4;
                for (int k = 0; k < count; ++k)
                {
                    if (!acceptPunct(","))
                    {
                        unexpected();
                        return false;
                    }
                    if (in.opcode == OpDefb)
                    {
                        if (cur().kind == TkIdentifier && (cur().text == "true" || cur().text == "false"))
                        {
                            in.immediate.push_back(cur().text == "true" ? 1u : 0u);
                            ++m_position;
                            continue;
                        }
                        unexpected();
                        return false;
                    }
                    bool negative = false;
                    if (isPunct("-") || isPunct("+"))      // one sign (observed: "- -1" is a syntax error)
                    {
                        negative = cur().text == "-";
                        ++m_position;
                    }
                    if (cur().kind != TkNumber)
                    {
                        unexpected();
                        return false;
                    }
                    if (in.opcode == OpDefi)
                    {
                        if (!cur().integer)
                        {
                            unexpected();
                            return false;
                        }
                        const long long v = static_cast<long long>(cur().value);
                        in.immediate.push_back(static_cast<uint32_t>(negative ? -v : v));
                    }
                    else
                    {
                        float f = static_cast<float>(cur().value);
                        if (negative)
                            f = -f;
                        uint32_t bits;
                        std::memcpy(&bits, &f, 4);
                        in.immediate.push_back(bits);
                    }
                    ++m_position;
                }
                p.instructions.push_back(in);
                return true;
            }

            bool parseDcl(Program &p, Instruction &in, const std::string &mnemonic, int line)
            {
                in.declaration = true;
                in.opcode = OpDcl;
                std::string rest = mnemonic.size() > 4 && mnemonic[3] == '_' ? mnemonic.substr(4) : std::string();
                int usage = -1;
                unsigned usageIndex = 0;
                if (!rest.empty())
                {
                    size_t digits = rest.size();
                    while (digits > 0 && std::isdigit(static_cast<unsigned char>(rest[digits - 1])))
                        --digits;
                    const std::string name = rest.substr(0, digits);
                    const std::string number = rest.substr(digits);
                    for (int u = 0; u < static_cast<int>(sizeof(kUsages) / sizeof(kUsages[0])); ++u)
                        if (name == kUsages[u])
                            usage = u;
                    if (!number.empty())
                        usageIndex = static_cast<unsigned>(std::atoi(number.c_str()));
                    if (usage < 0 || number.size() > 2 || usageIndex > 15)
                        usage = -1;
                }
                if (usage < 0)
                {
                    m_diagnostics.error(line, "syntax error : unexpected token '" + mnemonic + "'");
                    m_diagnostics.error(line, "invalid instruction modifiers '" + mnemonic + "'");
                    return false;
                }
                Operand o;
                o.line = cur().line;
                if (!parseDestination(o))
                    return false;
                in.operands.push_back(o);
                in.immediate.push_back(0x80000000u | static_cast<uint32_t>(usage) | (usageIndex << 16));
                in.control = static_cast<unsigned>(usage);
                in.immediate.push_back(usageIndex);
                p.instructions.push_back(in);
                return true;
            }

            // register name -> type / index (vs register file)
            bool parseRegister(Operand &o, bool allowBracket)
            {
                if (cur().kind != TkIdentifier)
                {
                    unexpected();
                    return false;
                }
                const std::string name = cur().text;
                const int line = cur().line;
                ++m_position;
                const unsigned level = versionLevel();
                auto invalid = [&]() {
                    m_diagnostics.error(line, "invalid register '" + name + "'");
                    return false;
                };
                if (name[0] == 'c' && name.find_first_not_of("0123456789", 1) == std::string::npos)
                {
                    // c<n>: the number is read modulo 2^32 (any length, leading zeros allowed: c0010 = c10); c<n>[...] adds it to the relative
                    // expression (observed: c99999999999[a0.x] = c[a0.x + 0x4876E7FF] -> c2047)
                    uint32_t index = 0;
                    for (size_t d = 1; d < name.size(); ++d)
                        index = index * 10u + static_cast<uint32_t>(name[d] - '0');
                    o.type = RtConst;
                    if (allowBracket && isPunct("["))
                        return parseRelative(o, name.size() > 1 ? index : 0u, name);
                    if (name.size() == 1 || index >= 8192)
                        return invalid();
                    static const int banks[4] = { RtConst, RtConst2, RtConst3, RtConst4 };
                    o.type = banks[index / 2048];
                    o.index = index % 2048;
                    return true;
                }
                if (name == "oPos")
                {
                    o.type = RtRastOut;
                    o.index = 0;
                    return true;
                }
                if (name == "oFog")
                {
                    o.type = RtRastOut;
                    o.index = 1;
                    return true;
                }
                if (name == "oPts")
                {
                    o.type = RtRastOut;
                    o.index = 2;
                    return true;
                }
                if (name == "aL")
                {
                    if (level < 0x200)
                        return invalid();
                    o.type = RtLoop;
                    o.index = 0;
                    return true;
                }
                struct Prefix { const char *prefix; int type; unsigned count; unsigned minimum; };
                const unsigned temps = level >= 0x201 ? 32u : 12u;
                const Prefix prefixes[] = {
                    { "oD", RtAttrOut, 2, 0x101 }, { "oT", RtTexCrdOut, 8, 0x101 }, { "r", RtTemp, temps, 0x101 }, { "v", RtInput, 16, 0x101 },
                    { "a", RtAddress, 1, 0x101 },   { "b", RtConstBool, 16, 0x200 }, { "i", RtConstInt, 16, 0x200 },
                    { "l", RtLabel, 2048, 0x200 }, { "p", RtPredicate, 1, 0x201 },
                };
                for (size_t k = 0; k < sizeof(prefixes) / sizeof(prefixes[0]); ++k)
                {
                    const size_t n = std::strlen(prefixes[k].prefix);
                    if (name.size() <= n || name.compare(0, n, prefixes[k].prefix) != 0)
                        continue;
                    const std::string digits = name.substr(n);
                    bool allDigits = !digits.empty() && digits.size() <= 5;
                    for (size_t d = 0; d < digits.size(); ++d)
                        allDigits = allDigits && std::isdigit(static_cast<unsigned char>(digits[d]));
                    if (!allDigits)
                        return invalid();
                    const unsigned index = static_cast<unsigned>(std::atoi(digits.c_str()));
                    if (index >= prefixes[k].count || level < prefixes[k].minimum)
                        return invalid();
                    o.type = prefixes[k].type;
                    o.index = index;
                    return true;
                }
                return invalid();
            }

            // c[a0.x + n], c[n + a0.x], c[a0.x], c<n>[a0.x + m], c[aL + n], c[n] ...  The register is (base + offsets) & 0x1fff split into the
            // four constant banks (observed: c[a0.x + 9000] -> c808, c20000[a0.x] -> CONST2 1568); 0xffffffff is no base / an invalid offset.
            bool parseRelative(Operand &o, uint32_t base, const std::string &name)
            {
                const int line = cur().line;
                ++m_position;      // '['
                uint32_t offset = base == 0xffffffffu ? 0u : base;
                bool haveRegister = false;
                for (;;)
                {
                    if (cur().kind == TkNumber && cur().integer)
                    {
                        const uint32_t value = static_cast<uint32_t>(cur().value);
                        if (value == 0xffffffffu)
                        {
                            m_diagnostics.error(line, "invalid register '" + name + "[...]'");
                            return false;
                        }
                        offset += value;      // c[a0.w + 4 + 3] = c7[a0.w] (observed)
                        ++m_position;
                    }
                    else if (cur().kind == TkIdentifier && !haveRegister && (cur().text == "a0" || cur().text == "aL"))
                    {
                        if (cur().text == "aL" && versionLevel() < 0x200)
                        {
                            m_diagnostics.error(cur().line, "invalid register 'aL'");
                            return false;
                        }
                        o.relativeType = cur().text == "a0" ? RtAddress : RtLoop;
                        haveRegister = true;
                        ++m_position;
                        if (isPunct(".") && o.relativeType == RtLoop)
                        {
                            m_diagnostics.error(cur().line, "scalar registers cannot be swizzled");      // c[aL.x] (X2022)
                            return false;
                        }
                        if (isPunct("."))
                        {
                            ++m_position;
                            if (cur().kind != TkIdentifier || cur().text.size() != 1 || std::strchr("xyzwrgba", cur().text[0]) == nullptr)
                            {
                                unexpected();
                                return false;
                            }
                            o.relativeComponent = static_cast<unsigned>(std::strchr("xyzw", cur().text[0]) ? std::strchr("xyzw", cur().text[0]) - "xyzw"
                                                                                                           : std::strchr("rgba", cur().text[0]) - "rgba");
                            o.relativeComponentGiven = true;
                            ++m_position;
                        }
                    }
                    else
                    {
                        unexpected();
                        return false;
                    }
                    if (acceptPunct("+"))
                        continue;
                    if (acceptPunct("]"))
                        break;
                    unexpected();
                    return false;
                }
                static const int banks[4] = { RtConst, RtConst2, RtConst3, RtConst4 };
                if (!haveRegister)
                {
                    // c[n]: a plain constant register
                    if (offset >= 8192)
                    {
                        m_diagnostics.error(line, "invalid register '" + name + "[" + std::to_string(offset) + "]'");
                        return false;
                    }
                    o.type = banks[offset / 2048];
                    o.index = offset % 2048;
                    return true;
                }
                o.relative = true;
                const uint32_t index = offset & 0x1fffu;
                o.type = banks[index / 2048];
                o.index = index % 2048;
                return true;
            }

            bool componentIndex(char c, unsigned &out) const
            {
                const char *x = std::strchr("xyzw", c);
                if (x && c)
                {
                    out = static_cast<unsigned>(x - "xyzw");
                    return true;
                }
                const char *r = std::strchr("rgba", c);
                if (r && c)
                {
                    out = static_cast<unsigned>(r - "rgba");
                    return true;
                }
                return false;
            }

            bool parseSwizzle(Operand &o)
            {
                if (!isPunct("."))
                    return true;
                ++m_position;
                if (cur().kind != TkIdentifier || cur().text.size() > 4)
                {
                    unexpected();
                    return false;
                }
                const std::string s = cur().text;
                unsigned components[4];
                for (size_t k = 0; k < s.size(); ++k)
                    if (!componentIndex(s[k], components[k]))
                    {
                        m_diagnostics.error(cur().line, "invalid swizzle '" + s + "'");
                        ++m_position;
                        return false;
                    }
                for (size_t k = s.size(); k < 4; ++k)
                    components[k] = components[s.size() - 1];
                o.swizzle = components[0] | (components[1] << 2) | (components[2] << 4) | (components[3] << 6);
                o.swizzleGiven = true;
                ++m_position;
                return true;
            }

            bool parseDestination(Operand &o)
            {
                if (!parseRegister(o, false))
                    return false;
                if (!isPunct("."))
                    return true;
                ++m_position;
                if (cur().kind != TkIdentifier || cur().text.size() > 4)
                {
                    unexpected();
                    return false;
                }
                const std::string s = cur().text;
                const int line = cur().line;
                ++m_position;
                unsigned mask = 0;
                int last = -1;
                for (size_t k = 0; k < s.size(); ++k)
                {
                    unsigned c;
                    if (!componentIndex(s[k], c) || static_cast<int>(c) <= last)
                    {
                        m_diagnostics.error(line, "invalid mask '" + s + "'");
                        m_diagnostics.error(line, "Dest write mask cannot be empty.");
                        o.mask = 0;
                        o.maskGiven = true;
                        return true;      // the instruction is kept (D3DX goes on validating with an empty mask)
                    }
                    last = static_cast<int>(c);
                    mask |= 1u << c;
                }
                o.mask = mask;
                o.maskGiven = true;
                return true;
            }

            bool parseSource(Operand &o)
            {
                unsigned modifier = 0;
                if (acceptPunct("-"))
                    modifier = 1;                       // D3DSPSM_NEG
                else if (versionLevel() >= 0x201 && acceptPunct("!"))
                    modifier = 13;                      // D3DSPSM_NOT (predicate sources of if / callnz)
                if (!parseRegister(o, true))
                    return false;
                o.modifier = modifier;
                return parseSwizzle(o);
            }

            const std::vector<Token> &m_tokens;
            Diagnostics &m_diagnostics;
            size_t m_position = 0;
            Program *m_program = nullptr;
        };

        // ================================================================================================ validation (vs)
        // The rules D3DX applies (each observed in the original's diagnostics, the X#### code of the original's message in the comment).  Errors found
        // while assembling the instructions make D3DXERR_INVALIDDATA; the end-of-program checks (oPos, slot count, subroutine structure, vs_1_1 oT gaps)
        // make E_FAIL.
        const char kComponentNames[4] = { 'x', 'y', 'z', 'w' };

        class Validator
        {
        public:
            Validator(const Program &p, Diagnostics &d) : m_program(p), m_diagnostics(d) {}

            void run()
            {
                m_level = m_program.major == 1 ? 0x101u : m_program.minor == 0 ? 0x200u : 0x201u;
                bool seenInstruction = false;
                int slots = 0;
                int lastLine = 0;
                bool aborted = false;
                for (size_t n = 0; n < m_program.instructions.size() && !aborted; ++n)
                {
                    const Instruction &in = m_program.instructions[n];
                    lastLine = in.line;
                    if (in.declaration)
                    {
                        if (seenInstruction)
                        {
                            // X6020 (dcl) / X5337 (def) in vs_1_1, X5730 from vs_2_0 on
                            m_diagnostics.error(in.line, "def or dcl instructions must appear before other instructions.");
                        }
                        declaration(in);
                        continue;
                    }
                    seenInstruction = true;
                    slots += m_level == 0x101 ? in.info->slots11 : in.info->slots20;
                    if (in.predicated && m_level >= 0x201)
                        slots += 1;
                    aborted = !instruction(in, n);
                }
                if (aborted)
                    return;
                if (!m_flow.empty())      // X5907 / X5908 (end-of-program: E_FAIL)
                    m_diagnostics.validation(lastLine, "End of shader reached and a flow control construct ('if' / 'rep' / 'loop') was not completed.");
                // ---- end-of-program checks (E_FAIL)
                const int maximumSlots = m_level == 0x101 ? 128 : 256;
                if (slots > maximumSlots)       // X5349
                    m_diagnostics.validation(lastLine, "Number of instruction slots used too high: " + std::to_string(slots) + ". Max. allowed is " +
                                                 std::to_string(maximumSlots) + ".");
                if (m_level == 0x101 && m_written[key(RtRastOut, 0)] != 0xf)     // X5351 / X5350 (vs_1_1 only: vs_2_0 / vs_2_x accept it, observed)
                    m_diagnostics.validation(lastLine, m_written[key(RtRastOut, 0)] == 0 ? "Vertex shader must write all four components (xyzw) of oPos output register."
                                                                               : "Vertex shader must minimally write all four components (xyzw) of oPos output register.");
                for (unsigned t = 0; t < 8 && m_level == 0x101; ++t)      // X5427 (vs_2_0 accepts gaps: observed)
                {
                    const unsigned m = m_written[key(RtTexCrdOut, t)];
                    if (m != 0 && m != 1 && m != 3 && m != 7 && m != 15)
                        m_diagnostics.validation(lastLine, "By the end of a vertex shader, any oTn register written must not have gaps in components, starting from x, in order xyzw. oT" +
                                                     std::to_string(t));
                }
                for (std::set<unsigned>::const_iterator it = m_calledLabels.begin(); it != m_calledLabels.end(); ++it)
                    if (!m_labels.count(*it))      // X5885
                        m_diagnostics.validation(lastLine, "Subroutine with label #" + std::to_string(*it) + " called, but never defined.");
                for (std::map<unsigned, int>::const_iterator it = m_labels.begin(); it != m_labels.end(); ++it)
                    if (!m_calledLabels.count(it->first))      // X5888
                        m_diagnostics.validation(lastLine, "Subroutine label #" + std::to_string(it->first) + " never referenced.");
                if (m_inSubroutine && !m_lastWasRet)      // X5891
                    m_diagnostics.validation(lastLine, "End of shader reached without 'ret' to terminate subroutine.");
                if (m_staticFlow > 16)      // X5520
                    m_diagnostics.validation(lastLine, "Too may static flow control instructions (" + std::to_string(m_staticFlow) + ") for this shader model.  Maximum allowed is 16.");
                loopRegisterInSubroutines();
            }

        private:
            static unsigned key(int type, unsigned index) { return (static_cast<unsigned>(type) << 16) | index; }
            static bool isConstant(int type) { return type == RtConst || type == RtConst2 || type == RtConst3 || type == RtConst4; }
            static bool replicate(unsigned swizzle)
            {
                const unsigned c = swizzle & 3u;
                return swizzle == (c | (c << 2) | (c << 4) | (c << 6));
            }
            static bool sameRegister(const Operand &a, const Operand &b) { return a.type == b.type && a.index == b.index && !a.relative && !b.relative; }

            void declaration(const Instruction &in)
            {
                const Operand &o = in.operands[0];
                if (in.opcode == OpDcl)
                {
                    if (o.type != RtInput)
                    {
                        m_diagnostics.error(in.line, "dcl: invalid register");
                        return;
                    }
                    const unsigned usage = in.control;
                    const unsigned usageIndex = in.immediate[1];
                    if (usage == 8)      // X5975
                    {
                        m_diagnostics.error(in.line, "dcl usage 'tessfactor' is not permitted for vertex input shaders.");
                        return;
                    }
                    if (usage == 9)      // X5976
                    {
                        m_diagnostics.error(in.line, "Input cannot be dcl'd with usage+index positiont" + std::to_string(usageIndex) +
                                               ", as vertex data containing this semantic has special meaning to the API: skip vertex processing altogether.");
                        return;
                    }
                    if (m_declaredInputs.count(o.index))      // X5632
                    {
                        m_diagnostics.error(in.line, "Register v" + std::to_string(o.index) + " has already been declared.");
                        return;
                    }
                    if (!m_usages.insert((usage << 8) | usageIndex).second)      // X5637
                    {
                        m_diagnostics.error(in.line, std::string("dcl usage: ") + kUsages[usage] + std::to_string(usageIndex) + " has already been specified.");
                        return;
                    }
                    m_declaredInputs.insert(o.index);
                    m_initialized[key(RtInput, o.index)] |= o.mask;
                    return;
                }
                if (in.opcode == OpDef && o.relative)
                    m_diagnostics.error(in.line, "def: relative addressing is not allowed");
                if (in.opcode == OpDefi)
                {
                    const int x = static_cast<int>(in.immediate[0]), y = static_cast<int>(in.immediate[1]), z = static_cast<int>(in.immediate[2]),
                              w = static_cast<int>(in.immediate[3]);
                    if (!m_definedInts.insert(o.index).second)      // X5599
                        m_diagnostics.error(in.line, "i" + std::to_string(o.index) + " already def'd in the shader.");
                    if (x < 0)                                     // X5991
                        m_diagnostics.error(in.line, "loop or rep iteration count cannot be negative.");
                    else if (x > 255)                              // X5998
                        m_diagnostics.error(in.line, "loop or rep iteration count cannot be greater than 255.");
                    if (y < 0 || y > 255)                          // X6004
                        m_diagnostics.error(in.line, "loop initial value must be in the range [0, 255].");
                    if (z < -128 || z > 127)                       // X6006
                        m_diagnostics.error(in.line, "loop step value must be in the range [-128, 127].");
                    if (w != 0)                                    // X5999
                        m_diagnostics.error(in.line, "i#.w has no meaning; it must simply be 0.");
                }
                if (in.opcode == OpDefb && !m_definedBools.insert(o.index).second)      // X5600
                    m_diagnostics.error(in.line, "b" + std::to_string(o.index) + " already def'd in the shader.");
            }

            // components of source k the instruction reads (bit i = component i of the register)
            unsigned readMask(const Instruction &in, size_t k, unsigned swizzle, unsigned destMask) const
            {
                auto comp = [swizzle](unsigned i) { return 1u << ((swizzle >> (2 * i)) & 3u); };
                switch (in.info->read)
                {
                case RkPerComponent:
                {
                    unsigned m = 0;
                    for (unsigned i = 0; i < 4; ++i)
                        if (destMask & (1u << i))
                            m |= comp(i);
                    return m;
                }
                case RkDp3:
                case RkXyz:
                    return comp(0) | comp(1) | comp(2);
                case RkDp4:
                    return comp(0) | comp(1) | comp(2) | comp(3);
                case RkScalar:
                    return comp(0);
                case RkMatrix:
                {
                    const bool threeWide = in.opcode == OpM3x2 || in.opcode == OpM3x3 || in.opcode == OpM3x4;
                    return threeWide ? (comp(0) | comp(1) | comp(2)) : (comp(0) | comp(1) | comp(2) | comp(3));
                }
                case RkLit:
                    return comp(0) | comp(1) | comp(3);
                case RkDst:
                    return k == 1 ? (comp(1) | comp(2)) : (comp(1) | comp(3));
                case RkSincos:
                    return k == 1 ? comp(0) : 0xfu;
                case RkNone:
                    return comp(0) | comp(1) | comp(2) | comp(3);
                }
                return 0xf;
            }

            static int matrixRows(int opcode)
            {
                switch (opcode)
                {
                case OpM4x4: return 4;
                case OpM4x3: return 3;
                case OpM3x4: return 4;
                case OpM3x3: return 3;
                case OpM3x2: return 2;
                default: return 1;
                }
            }

            static std::string registerName(int type, unsigned index)
            {
                switch (type)
                {
                case RtTemp: return "r" + std::to_string(index);
                case RtInput: return "v" + std::to_string(index);
                case RtAddress: return "a" + std::to_string(index);
                default: return "register";
                }
            }

            void checkRead(int line, int type, unsigned index, unsigned components)
            {
                if (type == RtInput && m_level >= 0x200 && !m_declaredInputs.count(index))      // X5702
                {
                    m_diagnostics.error(line, "Input register v" + std::to_string(index) + " was not declared with a dcl statement.");
                    return;
                }
                if (m_level >= 0x200)
                    return;      // from vs_2_0 on D3DX checks only that inputs are declared (observed: partial temps / a0 components read freely)
                if (type != RtTemp && type != RtInput && type != RtAddress)
                    return;
                const unsigned missing = components & ~m_initialized[key(type, index)];
                if (missing)      // X5326
                {
                    std::string text = "Read of uninitialized component(*) in " + registerName(type, index) + ":";
                    for (unsigned i = 0; i < 4; ++i)
                        text += std::string(" ") + ((missing & (1u << i)) ? "*" : "") + kComponentNames[i] + "/" + std::to_string(i);
                    m_diagnostics.error(line, text);
                }
            }

            // the predicate components a predicated instruction reads: the swizzle through the destination write mask (observed: "(p0) mov r1.x" reads p0.x only)
            void readPredicate(int line, unsigned swizzle, unsigned destMask)
            {
                unsigned reads = 0;
                for (unsigned i = 0; i < 4; ++i)
                    if (destMask & (1u << i))
                        reads |= 1u << ((swizzle >> (2 * i)) & 3u);
                if (reads & ~m_predicate)      // X5368
                    m_diagnostics.error(line, "Predicate register read, but uninitialized.");
            }

            bool inLoop(bool loopOnly) const
            {
                for (size_t k = 0; k < m_flow.size(); ++k)
                    if (m_flow[k] == OpLoop || (!loopOnly && m_flow[k] == OpRep))
                        return true;
                return false;
            }

            // false: D3DX aborts the validation ("Aborting shader validation")
            bool instruction(const Instruction &in, size_t position)
            {
                const OpcodeInfo &info = *in.info;
                const int line = in.line;
                const size_t first = static_cast<size_t>(info.destinations);
                const unsigned destMask = info.destinations ? in.operands[0].mask : 0xfu;

                // ---- subroutine structure: 'ret' at the outermost level must be followed by a label or the end (X5882); a label only after a 'ret' (X5496)
                if (m_lastWasRet && in.opcode != OpLabel)
                {
                    m_diagnostics.error(line, "A 'ret' instruction must be followed by either (1) the end of the shader or (2) a 'label' instruction. Aborting shader validation.");
                    return false;
                }
                if (in.opcode == OpLabel && !m_lastWasRet)
                {
                    m_diagnostics.error(line, "'label' is only permitted directly after a 'ret' instruction. Aborting shader validation.");
                    return false;
                }
                if (in.opcode == OpRet && !m_flow.empty())      // X5834
                {
                    m_diagnostics.error(line, "'ret' instruction not permitted from inside any flow control block. Aborting shader validation.");
                    return false;
                }
                m_lastWasRet = in.opcode == OpRet;
                (void)position;

                // ---- operand register kinds
                for (size_t k = 0; k < in.operands.size(); ++k)
                    if (!operandAllowed(in, k, k < first))
                    {
                        m_diagnostics.error(in.operands[k].line, "invalid register for this operand");
                        return true;
                    }
                for (size_t k = 0; k < in.operands.size(); ++k)
                    if (in.operands[k].type == RtLabel && in.operands[k].index > 15)      // X5682 / X5361
                        m_diagnostics.error(line, "Invalid reg num: " + std::to_string(in.operands[k].index) + " for first source param. Max allowed for this type is 15.");
                // ---- flow control operands: aL / b# / l# take no swizzle (X2022), i# the default one (X5953), no negate (X5694); a predicate source
                //      takes a replicate swizzle or .xyzw (X5672) and only the not modifier (X5673)
                for (size_t k = first; k < in.operands.size(); ++k)
                {
                    const Operand &s = in.operands[k];
                    if ((s.type == RtLoop || s.type == RtConstBool || s.type == RtLabel) && s.swizzleGiven)
                        m_diagnostics.error(line, "scalar registers cannot be swizzled");
                    else if (s.type == RtConstInt && s.swizzleGiven && s.swizzle != 0xe4)
                        m_diagnostics.error(line, "Parameter(s) for loop instruction must specify default swizzle (.xyzw, or none specified.)");
                    else if (s.type == RtPredicate && s.swizzle != 0xe4 && !replicate(s.swizzle))
                        m_diagnostics.error(line, "Source predicate p0 must use one of the following swizzles: .x | .y | .z | .w | .xyzw (same as swizzle not present)");
                    if ((s.type == RtLoop || s.type == RtConstBool || s.type == RtLabel || s.type == RtConstInt || s.type == RtPredicate) && s.modifier == 1)
                        m_diagnostics.error(line, std::string("Cannot use negate on source parameter(s) to ") + (info.name ? info.name : "this") + " instruction.");
                }
                if (in.predicated && in.predicate.swizzle != 0xe4 && !replicate(in.predicate.swizzle))
                    m_diagnostics.error(line, "Source predicate p0 must use one of the following swizzles: .x | .y | .z | .w | .xyzw (same as swizzle not present)");

                // ---- flow control
                switch (in.opcode)
                {
                case OpIf: case OpIfc:

                    if (in.opcode == OpIf && in.operands[0].type == RtConstBool)
                    {
                        ++m_staticFlow;
                        m_flow.push_back(kStaticIf);
                    }
                    else
                        m_flow.push_back(in.opcode);
                    break;
                case OpLoop: case OpRep:
                {
                    int depth = 1;
                    for (size_t k = 0; k < m_flow.size(); ++k)
                        depth += (m_flow[k] == OpLoop || m_flow[k] == OpRep) ? 1 : 0;
                    const int limit = m_level >= 0x201 ? 4 : 1;
                    if (depth > limit)      // X5829
                    {
                        m_diagnostics.error(line, "Depth of loop nesting exceeds limit of " + std::to_string(limit) + ". Aborting shader validation.");
                        return false;
                    }
                    m_flow.push_back(in.opcode);
                    ++m_staticFlow;
                    break;
                }
                case OpElse:
                    if (m_flow.empty() || (m_flow.back() != OpIf && m_flow.back() != OpIfc && m_flow.back() != kStaticIf))      // X5898
                    {
                        m_diagnostics.error(line, "'else' instruction does not match up to an 'if'. Aborting shader validation.");
                        return false;
                    }
                    if (m_flow.back() == kStaticIf)
                        ++m_staticFlow;
                    m_flow.back() = -m_flow.back();
                    break;
                case OpEndif:
                    if (m_flow.empty() || (std::abs(m_flow.back()) != OpIf && std::abs(m_flow.back()) != OpIfc && std::abs(m_flow.back()) != kStaticIf))      // X5841
                    {
                        m_diagnostics.error(line, "'endif' instruction does not match up to an 'if' or 'else'. Aborting shader validation.");
                        return false;
                    }
                    m_flow.pop_back();
                    break;
                case OpEndloop:
                    if (m_flow.empty() || m_flow.back() != OpLoop)
                    {
                        m_diagnostics.error(line, "'endloop' instruction does not match up to a 'loop'. Aborting shader validation.");
                        return false;
                    }
                    m_flow.pop_back();
                    break;
                case OpEndrep:
                    if (m_flow.empty() || m_flow.back() != OpRep)      // X5838
                    {
                        m_diagnostics.error(line, "'endrep' instruction does not match up to a 'rep'. Aborting shader validation.");
                        return false;
                    }
                    m_flow.pop_back();
                    break;
                case OpBreak: case OpBreakc: case OpBreakp:
                    if (!inLoop(false))      // X5900
                    {
                        m_diagnostics.error(line, "'break' instruction not within a local loop/rep construct. Aborting shader validation.");
                        return false;
                    }

                    break;
                case OpLabel:
                    m_inSubroutine = true;
                    m_currentLabel = static_cast<int>(in.operands[0].index);
                    if (m_labels.count(in.operands[0].index))
                        m_diagnostics.error(line, "label l" + std::to_string(in.operands[0].index) + " already defined");
                    m_labels[in.operands[0].index] = line;      // (the predicate stays initialized across labels: observed)
                    break;
                case OpCall: case OpCallnz:
                {
                    const unsigned target = in.operands[0].index;
                    if (m_labels.count(target))      // X5825
                    {
                        m_diagnostics.error(line, "Cannot call subroutine label defined earlier in shader (label #" + std::to_string(target) +
                                            " in this case).  Subroutine call must reference label defined later in shader. Aborting shader validation.");
                        return false;
                    }
                    // X5861: call nesting (vs_2_0: 1, a subroutine cannot call another one; vs_2_x: 4); an uncalled subroutine counts as depth 1
                    const int callerDepth = m_currentLabel < 0 ? 0 : (m_labelDepth.count(m_currentLabel) ? m_labelDepth[m_currentLabel] : 1);
                    const int limit = m_level >= 0x201 ? 4 : 1;
                    if (callerDepth + 1 > limit)
                    {
                        m_diagnostics.error(line, "Depth of subroutine call nesting exceeds limit of " + std::to_string(limit) + ". Aborting shader validation.");
                        return false;
                    }
                    int &known = m_labelDepth[static_cast<int>(target)];
                    known = std::max(known, callerDepth + 1);
                }
                    m_calledLabels.insert(in.operands[0].index);
                    m_calls.push_back(std::make_pair(m_currentLabel, in.operands[0].index));
                    m_callLines.push_back(line);
                    m_callInLoop.push_back(inLoop(true));
                    if (in.opcode == OpCall || in.operands[1].type == RtConstBool)
                        ++m_staticFlow;

                    break;
                default:
                    break;
                }

                // ---- destination rules
                if (info.destinations)
                {
                    const Operand &d = in.operands[0];
                    const bool scalarOutput = d.type == RtRastOut && d.index != 0;
                    if (scalarOutput && d.maskGiven)      // X2022
                        m_diagnostics.error(line, "scalar registers cannot be masked");
                    if (d.type == RtAddress && m_level == 0x101 && (!d.maskGiven || d.mask != 1))      // X5328
                        m_diagnostics.error(line, "Format for address register must be a0.x.");
                    if (destMask == 0)      // X5334
                        m_diagnostics.error(line, "Dest write mask cannot be empty.");
                    if (scalarOutput && (in.opcode == OpLit || in.opcode == OpDst))      // X5441 / X5436
                        m_diagnostics.error(line, std::string(info.name) + " instruction cannot write to scalar output registers (oFog, oPts).");
                    if (scalarOutput && info.read == RkMatrix)      // X5482
                        m_diagnostics.error(line, "M*x* matrix instructions cannot write to scalar output registers (oFog, oPts).");
                    if (scalarOutput && info.read == RkPerComponent)
                        for (size_t k = first; k < in.operands.size(); ++k)
                            if (!in.operands[k].swizzleGiven || !replicate(in.operands[k].swizzle))      // X5430 / X5398
                            {
                                m_diagnostics.error(line, "When writing to scalar output register, " + std::string(info.name) +
                                                    " instruction must use replicate swizzle on source parameter(s), in order to select single component.");
                                break;
                            }
                    // instruction specific destination rules
                    switch (in.opcode)
                    {
                    case OpFrc:
                        if (m_level == 0x101 && !(d.maskGiven && (d.mask == 0x2 || d.mask == 0x3)))      // X5340
                            m_diagnostics.error(line, "The only valid write masks for the FRC instruction are .xy and .y.");
                        break;
                    case OpM4x4: case OpM3x4:
                        if (d.mask != 0xf)      // X5477 / X5478
                            m_diagnostics.error(line, std::string(in.opcode == OpM4x4 ? "M4x4" : "M3x4") + " instruction must use destination writemask: .xyzw (same as not specifying mask)");
                        break;
                    case OpM3x2:
                        if (d.mask != 0x3 || (m_level >= 0x200 && !d.maskGiven))      // X5477 / X5478 (vs_2_0 wants the mask written out)
                            m_diagnostics.error(line, "M3x2 instruction must use destination writemask: .xy");
                        break;
                    case OpM3x3: case OpM4x3:
                        if (d.mask != 0x7 || (m_level >= 0x200 && !d.maskGiven))
                            m_diagnostics.error(line, std::string(in.opcode == OpM3x3 ? "M3x3" : "M4x3") + " instruction must use destination writemask: .xyz");
                        break;
                    case OpCrs:
                        if (d.mask == 0 || (d.mask & 0x8) || !d.maskGiven)      // X5454
                            m_diagnostics.error(line, "Write mask for CRS must be one of: .x | .y | .z | .xy | .xz | .yz | .xyz (or rgba equivalent)");
                        break;
                    case OpNrm:
                        if (d.type != RtTemp)      // X5464
                            m_diagnostics.error(line, "Dest register type for NRM must be temp (r#).");
                        else if (d.mask != 0xf && d.mask != 0x7)      // X5450
                            m_diagnostics.error(line, "Dest writemask for NRM must be .xyzw (default) or .xyz (or equivalent rgba notation)");
                        break;
                    case OpPow:
                        if (d.type != RtTemp)      // X5465
                            m_diagnostics.error(line, "Dest register type for POW must be temp (r#).");
                        break;
                    case OpLrp:
                        if (d.type != RtTemp)      // X5467
                            m_diagnostics.error(line, "Dest register type for LRP must be temp (r#).");
                        break;
                    case OpSincos:
                        if (d.type != RtTemp)      // X5469
                            m_diagnostics.error(line, "Dest register type for SINCOS must be temp (r#).");
                        else if (!d.maskGiven || (d.mask != 0x1 && d.mask != 0x2 && d.mask != 0x3))      // X5545
                            m_diagnostics.error(line, "Dest mask for SINCOS must be one of: .x | .y | .xy");
                        break;

                    default:
                        break;
                    }
                }

                // ---- source rules
                std::set<unsigned> constants;      // distinct constant registers (relative ones by address register, component and offset)
                std::set<unsigned> inputs;
                int constantReads = 0;
                bool absoluteConstant = false;
                std::set<unsigned> relativeForms;
                for (size_t k = first; k < in.operands.size(); ++k)
                {
                    const Operand &s = in.operands[k];
                    if (info.read == RkScalar || (info.read == RkSincos && k == first))
                    {
                        if (!s.swizzleGiven && m_level == 0x101)
                            ;      // .w is selected (encoded below)
                        else if (!s.swizzleGiven || !replicate(s.swizzle))      // X5485 (vs_1_1) / X5794
                            m_diagnostics.error(line, std::string(info.name) + " requires replicate swizzle for the source parameter");
                    }
                    if (s.relative)
                    {
                        if (m_level == 0x101 && (s.relativeType != RtAddress || !s.relativeComponentGiven || s.relativeComponent != 0))      // X2007
                            m_diagnostics.error(line, "only a0.x is allowed as a relative address register in vs_1_1");
                        if (m_level >= 0x200 && s.relativeType == RtAddress && !s.relativeComponentGiven)
                            m_diagnostics.error(line, "relative address register a0 needs a component");
                        if (s.relativeType == RtAddress)
                            checkRead(line, RtAddress, 0, 1u << (m_level == 0x101 ? 0 : s.relativeComponent));
                        else if (!inLoop(true))
                        {
                            if (m_currentLabel >= 0)
                                m_labelsUsingAl.insert(m_currentLabel);      // decided by the call sites (X5705)
                            else
                                m_diagnostics.error(line, "aL can only be referenced inside a loop/endloop block, or in a subroutine always called from one.");
                        }
                        relativeForms.insert((static_cast<unsigned>(s.relativeType) << 24) | (s.relativeComponent << 16) | (static_cast<unsigned>(s.type) << 12) | s.index);
                    }
                    if (isConstant(s.type))
                    {
                        ++constantReads;
                        if (!s.relative)
                            absoluteConstant = true;
                        constants.insert(s.relative ? (0x80000000u | (static_cast<unsigned>(s.relativeType) << 24) | (s.relativeComponent << 16) |
                                                       (static_cast<unsigned>(s.type) << 12) | s.index)
                                                    : key(s.type, s.index));
                    }
                    if (s.type == RtInput)
                        inputs.insert(s.index);
                }
                if (in.opcode != OpSincos)
                {
                    if (relativeForms.size() > 1)      // X5342 / X5743
                        m_diagnostics.error(line, "Different relative addressing of constant registers cannot be combined in one instruction.");
                    if (!relativeForms.empty() && absoluteConstant)      // X5343 / X5747
                        m_diagnostics.error(line, "Absolute and relative addressing of constant registers cannot be combined in one instruction.");
                    if (constants.size() > 1)      // X5346 / X5393
                        m_diagnostics.error(line, std::to_string(constants.size()) + " different constant registers (c#) read by instruction.");
                    if (m_level >= 0x200 && constantReads > 2)      // X5366
                        m_diagnostics.error(line, "More than 2 constants (even identical ones) cannot be read by an instruction.");
                }
                if (inputs.size() > 1)      // X5345 / X5392
                    m_diagnostics.error(line, std::to_string(inputs.size()) + " different input registers (v#) read by instruction.");

                // instruction specific source rules
                switch (in.opcode)
                {
                case OpM4x4: case OpM4x3: case OpM3x4: case OpM3x3: case OpM3x2:
                {
                    const Operand &d = in.operands[0], &s0 = in.operands[1], &s1 = in.operands[2];
                    if (sameRegister(d, s0))      // X5335
                        m_diagnostics.error(line, "Dest register cannot be the same as first source register for m*x* instructions.");
                    if (s1.modifier != 0)      // X5321
                        m_diagnostics.error(line, "Cannot negate second source parameter to vector*matrix instructions.");
                    if (s1.swizzleGiven && s1.swizzle != 0xe4)      // X5367
                        m_diagnostics.error(line, "Cannot swizzle second source parameter to vector*matrix instructions.");
                    if (isConstant(s0.type) && isConstant(s1.type))      // X5347
                        m_diagnostics.error(line, "Multiple constant registers cannot be read by a matrix op.");
                    break;
                }
                case OpCrs:
                {
                    const Operand &d = in.operands[0];
                    for (size_t k = 1; k < 3; ++k)
                        if (in.operands[k].swizzleGiven && in.operands[k].swizzle != 0xe4)      // X5453
                            m_diagnostics.error(line, "Swizzle not permitted on source paramters to CRS.");
                    if (sameRegister(d, in.operands[1]) || sameRegister(d, in.operands[2]))      // X5452
                        m_diagnostics.error(line, "Dest register for CRS cannot be the same as a source register.");
                    break;
                }
                case OpNrm:
                    if (sameRegister(in.operands[0], in.operands[1]))      // X5449
                        m_diagnostics.error(line, "Src and dest registers for NRM cannot be the same.");
                    break;
                case OpPow:
                    if (sameRegister(in.operands[0], in.operands[2]))      // X5455
                        m_diagnostics.error(line, "Dest register for POW cannot be the same as second source register.");
                    break;
                case OpLrp:
                    if (sameRegister(in.operands[0], in.operands[1]) || sameRegister(in.operands[0], in.operands[3]))      // X5456
                        m_diagnostics.error(line, "Dest register for LRP cannot be the same as first or third source register.");
                    break;
                case OpSincos:
                    if (sameRegister(in.operands[0], in.operands[1]))      // X5457
                        m_diagnostics.error(line, "Dest register for SINCOS cannot be the same as first source register.");
                    if (!isConstant(in.operands[2].type) || !isConstant(in.operands[3].type))      // X5458
                        m_diagnostics.error(line, "Second source paramter for SINCOS must be a constant register.");
                    else if (sameRegister(in.operands[2], in.operands[3]))      // X5460
                        m_diagnostics.error(line, "Second and third source parameters for SINCOS cannot be the same constant register.");
                    if ((in.operands[2].swizzleGiven && in.operands[2].swizzle != 0xe4) || (in.operands[3].swizzleGiven && in.operands[3].swizzle != 0xe4))      // X5463
                        m_diagnostics.error(line, "Second and third source parameters for SINCOS must use default swizzle.");
                    break;
                case OpSgn:
                {
                    const Operand &s0 = in.operands[1], &s1 = in.operands[2], &s2 = in.operands[3];
                    if (s1.type != RtTemp || s2.type != RtTemp || sameRegister(s1, s2))      // X5470
                        m_diagnostics.error(line, "Second and third source params for SGN must both be different temp (r#) registers.");
                    else if (sameRegister(s0, s1) || sameRegister(s0, s2))      // X5471
                        m_diagnostics.error(line, "First source param for SGN cannot be the same register as the second or third params.");
                    break;
                }
                case OpSetp:
                    break;
                default:
                    break;
                }

                // ---- uninitialized reads (vs_1_1) / undeclared inputs
                for (size_t k = first; k < in.operands.size(); ++k)
                {
                    const Operand &s = in.operands[k];
                    if (s.type == RtLabel || s.type == RtConstBool || s.type == RtConstInt || s.type == RtLoop || s.type == RtPredicate)
                        continue;
                    unsigned swizzle = s.swizzle;
                    if (info.read == RkScalar && !s.swizzleGiven && m_level == 0x101)
                        swizzle = 0xff;
                    const unsigned reads = readMask(in, k, swizzle, destMask);
                    const int rows = (info.read == RkMatrix && k == first + 1) ? matrixRows(in.opcode) : 1;
                    for (int r = 0; r < rows; ++r)
                        checkRead(line, s.type, s.index + static_cast<unsigned>(r), reads);
                }
                if (in.predicated)      // (only predicated instructions check it: if / callnz / breakp p0 read it freely, observed)
                    readPredicate(line, in.predicate.swizzle, destMask);

                // ---- writes
                if (info.destinations)
                {
                    const Operand &d = in.operands[0];
                    unsigned written = d.mask;
                    if (d.type == RtRastOut && d.index != 0)
                        written = 0xf;
                    m_initialized[key(d.type, d.index)] |= written;
                    m_written[key(d.type, d.index)] |= written;
                    if (d.type == RtPredicate)
                        m_predicate |= written;
                }
                return true;
            }

            bool operandAllowed(const Instruction &in, size_t k, bool destination) const
            {
                const Operand &o = in.operands[k];
                switch (in.opcode)
                {
                case OpCall: return o.type == RtLabel;
                case OpCallnz: return k == 0 ? o.type == RtLabel : (o.type == RtConstBool || (o.type == RtPredicate && m_level >= 0x201));
                case OpLoop: return k == 0 ? o.type == RtLoop : o.type == RtConstInt;
                case OpRep: return o.type == RtConstInt;
                case OpIf: return o.type == RtConstBool || (o.type == RtPredicate && m_level >= 0x201);
                case OpLabel: return o.type == RtLabel;
                case OpBreakp: return o.type == RtPredicate;
                case OpSetp: return destination ? o.type == RtPredicate : (o.type == RtTemp || o.type == RtInput || isConstant(o.type));
                default: break;
                }
                if (o.modifier == 13)
                    return false;      // '!' only on the predicate sources above
                if (destination)
                {
                    if (in.opcode == OpMova)
                        return o.type == RtAddress;
                    return o.type == RtTemp || o.type == RtRastOut || o.type == RtAttrOut || o.type == RtTexCrdOut ||
                           (o.type == RtAddress && m_level == 0x101 && in.opcode == OpMov);
                }
                return o.type == RtTemp || o.type == RtInput || isConstant(o.type);
            }

            // X5705: a subroutine that reads aL outside its own loops must be called only from inside loops (directly or through such subroutines)
            void loopRegisterInSubroutines()
            {
                std::set<int> needsLoop(m_labelsUsingAl.begin(), m_labelsUsingAl.end());
                bool changed = true;
                while (changed)
                {
                    changed = false;
                    for (size_t c = 0; c < m_calls.size(); ++c)
                        if (m_calls[c].first >= 0 && !m_callInLoop[c] && needsLoop.count(static_cast<int>(m_calls[c].second)) && needsLoop.insert(m_calls[c].first).second)
                            changed = true;
                }
                for (size_t c = 0; c < m_calls.size(); ++c)
                    if (m_calls[c].first < 0 && !m_callInLoop[c] && needsLoop.count(static_cast<int>(m_calls[c].second)))
                    {
                        m_diagnostics.error(m_callLines[c], "aL can only be referenced inside a loop/endloop block, or in a subroutine always called from one.");
                        return;
                    }
            }

            static const int kStaticIf = 1000;      // m_flow entry of an "if b#"

            const Program &m_program;
            Diagnostics &m_diagnostics;
            unsigned m_level = 0x101;
            int m_staticFlow = 0;
            std::map<int, int> m_labelDepth;
            std::set<int> m_labelsUsingAl;
            std::vector<bool> m_callInLoop;
            std::map<unsigned, unsigned> m_initialized;
            std::map<unsigned, unsigned> m_written;
            std::set<unsigned> m_declaredInputs;
            std::set<unsigned> m_usages;
            std::set<unsigned> m_definedInts, m_definedBools;
            std::vector<int> m_flow;
            std::map<unsigned, int> m_labels;
            std::set<unsigned> m_calledLabels;
            std::vector<std::pair<int, unsigned>> m_calls;      // (calling label or -1 for the main program, called label)
            std::vector<int> m_callLines;
            int m_currentLabel = -1;
            bool m_inSubroutine = false;
            bool m_lastWasRet = false;
            unsigned m_predicate = 0;
        };

        // ================================================================================================ encoder
        uint32_t destinationToken(const Operand &o)
        {
            unsigned mask = o.mask;
            if (o.type == RtRastOut && o.index != 0)
                mask = 0xf;
            return 0x80000000u | registerBits(o.type, o.index) | (mask << 16) | (o.relative ? 0x2000u : 0u);
        }

        void encode(const Program &p, std::vector<uint32_t> &out)
        {
            const bool lengths = p.major >= 2;
            out.push_back((p.pixel ? 0xffff0000u : 0xfffe0000u) | (static_cast<uint32_t>(p.major) << 8) | static_cast<uint32_t>(p.minor));
            for (size_t n = 0; n < p.instructions.size(); ++n)
            {
                const Instruction &in = p.instructions[n];
                std::vector<uint32_t> params;
                if (in.opcode == OpDcl)
                {
                    params.push_back(in.immediate[0]);
                    params.push_back(destinationToken(in.operands[0]));
                }
                else if (in.opcode == OpDef || in.opcode == OpDefi || in.opcode == OpDefb)
                {
                    params.push_back(destinationToken(in.operands[0]));
                    params.insert(params.end(), in.immediate.begin(), in.immediate.end());
                }
                else
                {
                    const size_t first = static_cast<size_t>(in.info->destinations);
                    if (first)
                        params.push_back(destinationToken(in.operands[0]));
                    if (in.predicated)
                        params.push_back(0x80000000u | registerBits(RtPredicate, 0) | (in.predicate.swizzle << 16) | (in.predicate.modifier << 24));
                    for (size_t k = first; k < in.operands.size(); ++k)
                    {
                        const Operand &s = in.operands[k];
                        unsigned swizzle = s.swizzle;
                        if (in.info->read == RkScalar && !s.swizzleGiven && p.major == 1)
                            swizzle = 0xff;
                        params.push_back(0x80000000u | registerBits(s.type, s.index) | (swizzle << 16) | (s.modifier << 24) | (s.relative ? 0x2000u : 0u));
                        if (s.relative && p.major >= 2)
                        {
                            const unsigned relativeSwizzle = s.relativeType == RtLoop ? 0xe4u : s.relativeComponent * 0x55u;
                            params.push_back(0x80000000u | registerBits(s.relativeType, 0) | (relativeSwizzle << 16));
                        }
                    }
                }
                int opcode = in.opcode;
                if (opcode == OpSub)
                {
                    // D3DX emits sub d, a, b as add d, a, -b (observed: lighting_fog_setup.inc "sub r11.xyz, cCameraPosition, r9" -> 00000002 ... 81e40009)
                    opcode = OpAdd;
                    const size_t b = params.size() - (in.operands[2].relative && p.major >= 2 ? 2 : 1);
                    params[b] ^= 0x01000000u;      // NONE <-> NEG
                }
                uint32_t token = static_cast<uint32_t>(opcode) | (in.control << 16);
                if (in.opcode == OpDcl)
                    token = OpDcl;
                if (lengths)
                    token |= static_cast<uint32_t>(params.size()) << 24;
                if (in.predicated)
                    token |= 0x10000000u;
                out.push_back(token);
                out.insert(out.end(), params.begin(), params.end());
            }
            out.push_back(0x0000ffffu);
        }
    }

    long assemble(const char *source, unsigned length, const Macro *defines, Include *include, unsigned flags, std::vector<uint32_t> &tokens,
                  std::string *errors)
    {
        tokens.clear();
        if (!source)
            return kInvalidCall;
        Diagnostics d;
        if (flags != 0)
        {
            d.notImplemented(0, "D3DXSHADER flags " + std::to_string(flags));
            if (errors)
                *errors = d.text;
            return kNotImplemented;
        }
        Preprocessor pre(include, d);
        for (const Macro *m = defines; m && m->name; ++m)
            pre.predefine(m->name, m->definition);
        std::string text;
        pre.run(source, length, text);
        Program program;
        if (!d.assemblyError)
        {
            std::vector<Token> lexed;
            lexAssembly(text, lexed, d);
            Parser parser(lexed, d);
            if (parser.parse(program) && !d.unsupported)
                Validator(program, d).run();
        }
        if (errors)
            *errors = d.text;
        if (d.unsupported)
            return kNotImplemented;
        if (d.assemblyError)
            return kInvalidData;
        if (d.validationError)
            return kFail;
        if (d.softError)
            return kInvalidData;
        encode(program, tokens);
        return kOk;
    }
}
