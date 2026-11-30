// StringId.cpp -- see StringId.h.
#include "StringId.h"

#include "LocalizationManager.h"
#include "UnicodeUtils.h"

#include <cctype>
#include <cstdlib>

const StringId StringId::cms_invalid;

StringId::StringId() : m_table(), m_text(), m_textIndex(0) {}

StringId::StringId(const std::string &table, const std::string &text) : m_table(table), m_text(text), m_textIndex(0) {}

StringId::StringId(const std::string &table, unsigned long textIndex) : m_table(table), m_text(), m_textIndex(textIndex) {}

// "@table:text" / "table:text" / "table:123" / "text" (no colon: the whole string is the text).
// Verified: the table keeps everything before the FIRST ':' with one leading '@' removed; an all-digit-leading second
// part becomes the text index (atoi), any other non-empty second part the text; an empty second part leaves both unset.
// KNOWN DIFFERENCE (undefined behaviour in the original): the digit test is the CRT isdigit called with the
// SIGN-EXTENDED char, i.e. _pctype[c] with c in -128..-1 for bytes >= 0x80 -- an out-of-bounds read of the bytes before the
// ctype table. In the shipped image four such bytes (0x83, 0x84, 0xFC, 0xFE) happen to read with the digit bit set (part of the
// read area is writable CRT state, so this is not a stable property); for those the original stores index atoi(...) == 0 and
// no text. This version uses the C-locale test on the unsigned byte (bytes >= 0x80 are never digits). The differential test
// covers 0x80 and 0xE9, where both agree.
StringId::StringId(const std::string &str) : m_table(), m_text(), m_textIndex(0)
{
    const size_t colonpos = str.find(':');
    if (colonpos != std::string::npos)
    {
        m_table = str.substr(0, colonpos);
        if (!m_table.empty() && m_table[0] == '@')
            m_table.erase(m_table.begin());

        const std::string second = str.substr(colonpos + 1);
        if (!second.empty())
        {
            if (std::isdigit(static_cast<unsigned char>(second[0])))
                m_textIndex = static_cast<unsigned long>(std::atoi(second.c_str()));
            else
                m_text = second;
        }
    }
    else
        m_text = str;
}

std::string StringId::getDebugString() const { return m_table + ":" + m_text; }

std::string StringId::getCanonicalRepresentation() const { return m_table + ":" + m_text; }

bool StringId::isValid() const { return !m_table.empty() && (!m_text.empty() || m_textIndex != 0); }
bool StringId::isInvalid() const { return m_table.empty() || (m_text.empty() && m_textIndex == 0); }

// empties both strings in place, index = 0
void StringId::clear()
{
    m_table.clear();
    m_text.clear();
    m_textIndex = 0;
}

// assign and reset the cached index
void StringId::setTable(const std::string &table)
{
    m_table = table;
    m_textIndex = 0;
}

void StringId::setText(const std::string &text)
{
    m_text = text;
    m_textIndex = 0;
}

void StringId::setTextIndex(unsigned long textIndex) const { m_textIndex = textIndex; }

// LocalizationManager::getManager.getLocalizedStringValue(*this, result, false) == SVC_ok
bool StringId::localize(Unicode::String &result) const
{
    return LocalizationManager::getManager().getLocalizedStringValue(*this, result, false) == LocalizationManager::SVC_ok;
}

// the result lives in a function-local static (reused by every call), returned by value
Unicode::String StringId::localize() const
{
    static Unicode::String str;
    str.clear();
    localize(str);
    return str;
}

bool StringId::localize(Unicode::String &result, const Unicode::NarrowString &locale) const
{
    return LocalizationManager::getManager(locale).getLocalizedStringValue(*this, result, false) == LocalizationManager::SVC_ok;
}

Unicode::String StringId::localize(const Unicode::NarrowString &locale) const
{
    static Unicode::String str;
    str.clear();
    localize(str, locale);
    return str;
}

// A string made of NUL-separated tokens: a token starting with '@' is replaced by the localized text of the
// StringId it names, any other token is copied. The accumulation buffer is a function-local static (as in the original).
Unicode::String StringId::decodeString(const Unicode::String &str)
{
    if (str.empty())
        return str;

    static Unicode::String result;
    result.clear();

    size_t pos = 0;
    while (pos != std::string::npos)
    {
        const size_t nullpos = (pos < str.size()) ? str.find(Unicode::unicode_char_t(0), pos) : std::string::npos;
        if (pos == 0 && nullpos == std::string::npos)
        {
            if (str[0] == '@')
            {
                const StringId sid(Unicode::wideToNarrow(str));
                return sid.localize();
            }
            return str;
        }

        const Unicode::String token = (nullpos == std::string::npos) ? (pos == 0 ? str : str.substr(pos)) : str.substr(pos, nullpos - pos);
        if (token.empty())
            break;

        if (token[0] == '@')
        {
            const StringId sid(Unicode::wideToNarrow(token));
            result += sid.localize();
        }
        else
            result += token;

        if (nullpos == std::string::npos)
            break;
        pos = nullpos + 1;
    }
    return result;
}

// skips the first character ('@') of the NUL-terminated contents
StringId StringId::decodeStringId(const Unicode::String &str)
{
    const Unicode::unicode_char_t *p = str.c_str();
    return StringId(Unicode::wideToNarrow(Unicode::String(p + 1)));
}
