// UILoaderToken.cpp -- see UILoaderToken.h.
#include "UILoaderToken.h"

#include <cstdio>

namespace
{
    const char *const BadEOF = "Encountered unexpected end of file";
    const char *const BadCharKnown = "Encountered unexpected character '%c', expected '%c'";

    typedef UINarrowString::const_iterator Iter;

    // *i, but a past-the-end iterator reads the string's NUL terminator like the original does
    inline char at(const UINarrowString &data, Iter i) { return i == data.end() ? '\0' : *i; }

    // the CRT ctype of the "C" locale applied to a (signed) char
    inline bool isSpaceCh(char c) { return UICType::isSpace(static_cast<unsigned char>(c)); }
    inline bool isAlnumCh(char c) { return UICType::isAlnum(static_cast<unsigned char>(c)); }

    inline bool eatWhitespace(const UINarrowString &data, Iter &i)
    {
        while (i != data.end() && isSpaceCh(*i))
            ++i;
        return i != data.end();
    }

    inline bool eatWhitespace(const UINarrowString &data, Iter &i, UINarrowString &err)
    {
        if (!eatWhitespace(data, i))
        {
            err = BadEOF;
            return false;
        }
        return true;
    }

    inline bool eatCharacter(const UINarrowString &data, Iter &i, UINarrowString &err)
    {
        if (++i == data.end())
        {
            err = BadEOF;
            return false;
        }
        return true;
    }

    inline bool eatCharacterAndTrailingWhitespace(const UINarrowString &data, Iter &i, UINarrowString &err)
    {
        return eatCharacter(data, i, err) && eatWhitespace(data, i, err);
    }

    void badCharKnown(UINarrowString &err, char got, char expected)
    {
        char scratch[256];
        std::snprintf(scratch, sizeof(scratch), BadCharKnown, got, expected);
        err = scratch;
    }

    // `Header += *i` / `AttributeValue += *i`: a (signed) char widened to the 16-bit code unit
    inline UIChar widen(char c) { return static_cast<UIChar>(c); }
}

bool UILoaderToken::CreateFromXML(const UINarrowString &data, Iter &i, UINarrowString &parseError)
{
    enum { InHeader, InAttributeName, InAttributeValue } state;
    char stringDelimiter = 0;

    AttributeName.clear();
    AttributeValue.clear();
    Header.clear();
    Attributes.clear();
    IsContainer = false;
    IsEndContainer = false;
    IsData = false;

    if (!eatWhitespace(data, i))   // running out of input here is fine: no parse error
        return false;

    if (*i != '<')
    {
        IsData = true;
        for (; at(data, i) != '<' && i != data.end(); ++i)
        {
            if (*i == '\\')
            {
                ++i;
                if (i == data.end())
                    return true;
            }
            Header.push_back(widen(*i));
        }
        return true;
    }

    if (!eatCharacter(data, i, parseError))
        return false;
    if (*i == '/')
    {
        IsEndContainer = true;
        if (!eatCharacter(data, i, parseError))
            return false;
    }
    else if (*i == '!' || *i == '?')
    {
        // comments / processing instructions: eat everything up to '>' and report "no token"
        for (; at(data, i) != '>' && i != data.end(); ++i)
        {
        }
        if (i != data.end())
            ++i;
        return false;
    }
    if (!eatWhitespace(data, i, parseError))
        return false;

    state = InHeader;
    for (;;)
    {
        switch (state)
        {
        case InHeader:
            if (isAlnumCh(*i))
            {
                Header.push_back(widen(*i));
                if (!eatCharacter(data, i, parseError))
                    return false;
            }
            else if (isSpaceCh(*i))
            {
                if (!eatWhitespace(data, i, parseError))
                    return false;
                if (*i == '>')
                {
                    if (!IsEndContainer)
                        IsContainer = true;
                    ++i;
                    return true;
                }
                else if (*i == '/')
                {
                    if (IsEndContainer)
                    {
                        badCharKnown(parseError, *i, '>');
                        return false;
                    }
                    if (!eatCharacter(data, i, parseError))
                        return false;
                    if (*i == '>')
                    {
                        IsContainer = false;
                        ++i;
                        return true;
                    }
                    badCharKnown(parseError, *i, '/');
                    return false;
                }
                state = InAttributeName;
            }
            else if (*i == '>')
            {
                if (!IsEndContainer)
                    IsContainer = true;
                ++i;
                return true;
            }
            else if (*i == '/')
            {
                if (IsEndContainer)
                {
                    badCharKnown(parseError, *i, '>');
                    return false;
                }
                if (!eatCharacter(data, i, parseError))
                    return false;
                if (*i == '>')
                {
                    IsContainer = false;
                    ++i;
                    return true;
                }
                badCharKnown(parseError, *i, '/');
                return false;
            }
            else
            {
                badCharKnown(parseError, *i, '>');
                return false;
            }
            break;

        case InAttributeName:
            if (isAlnumCh(*i) || *i == '.' || *i == '_' || *i == '+')
            {
                if (IsEndContainer)
                {
                    badCharKnown(parseError, *i, '>');
                    return false;
                }
                AttributeName += *i;
                if (!eatCharacter(data, i, parseError))
                    return false;
            }
            else
            {
                if (!eatWhitespace(data, i, parseError))
                    return false;
                if (*i != '=')
                {
                    badCharKnown(parseError, *i, '=');
                    return false;
                }
                if (!eatCharacterAndTrailingWhitespace(data, i, parseError))
                    return false;
                if (*i == '"')
                    stringDelimiter = '"';
                else if (*i == '\'')
                    stringDelimiter = '\'';
                else
                    stringDelimiter = 0;
                if (stringDelimiter != 0)
                {
                    if (!eatCharacter(data, i, parseError))
                        return false;
                }
                state = InAttributeValue;
            }
            break;

        case InAttributeValue:
        {
            if (*i == '\\')
            {
                if (!eatCharacter(data, i, parseError))
                    return false;
                AttributeValue.push_back(widen(*i));
                if (!eatCharacter(data, i, parseError))
                    return false;
                break;
            }
            bool endOfValue;
            if (stringDelimiter == 0)
                endOfValue = (*i == '>') || (*i == '/') || isSpaceCh(*i);
            else
                endOfValue = (*i == stringDelimiter);
            if (endOfValue)
            {
                Attributes[UILowerString(AttributeName)] = AttributeValue;
                AttributeName.clear();
                AttributeValue.clear();
                if (*i != '>' && *i != '/' && !eatCharacterAndTrailingWhitespace(data, i, parseError))
                    return false;
                if (*i == '>')
                {
                    IsContainer = true;
                    ++i;
                    return true;
                }
                else if (*i == '/')
                {
                    if (!eatCharacter(data, i, parseError))
                        return false;
                    if (*i == '>')
                    {
                        IsContainer = false;
                        ++i;
                        return true;
                    }
                    badCharKnown(parseError, *i, '>');
                    return false;
                }
                state = InAttributeName;
            }
            else
            {
                AttributeValue.push_back(widen(*i));
                if (!eatCharacter(data, i, parseError))
                    return false;
            }
            break;
        }
        }
    }
}

void UILoaderToken::WriteToString(UINarrowString &out) const
{
    if (IsData)
    {
        out.append(UIUnicode::wideToNarrow(Header));
    }
    else if (IsEndContainer)
    {
        out.append("</");
        out.append(UIUnicode::wideToNarrow(Header));
        out.append(">");
    }
    else
    {
        out.append("<");
        out.append(UIUnicode::wideToNarrow(Header));
        out.append(" ");
        for (UIStringMap::const_iterator i = Attributes.begin(); i != Attributes.end(); ++i)
        {
            if (i != Attributes.begin())
                out.append(" ");
            out.append(i->first.get());
            out.append(" = '");
            out.append(UIUnicode::wideToNarrow(i->second));
            out.append("'");
        }
        out.append(IsContainer ? ">" : "/>");
    }
}
