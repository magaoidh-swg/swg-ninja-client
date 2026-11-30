// StringId.h -- a (table, text) reference into the localized string tables (string/<locale>/<table>.stf).
//
#ifndef SWG_SHARED_LOCALIZATION_STRINGID_H
#define SWG_SHARED_LOCALIZATION_STRINGID_H

#include "Unicode.h"

#include <string>

class StringId
{
    friend int operator-(const StringId &lhs, const StringId &rhs);
    friend bool operator!=(const StringId &lhs, const StringId &rhs);
    friend bool operator==(const StringId &lhs, const StringId &rhs);
    friend bool operator<(const StringId &lhs, const StringId &rhs);

public:
    static const StringId cms_invalid;

    StringId();
    StringId(const std::string &table, const std::string &text);
    StringId(const std::string &table, unsigned long textIndex);
    explicit StringId(const std::string &canonicalRepresentation);

    const std::string &getTable() const { return m_table; }
    const std::string &getText() const { return m_text; }
    unsigned long getTextIndex() const { return m_textIndex; }

    bool isInvalid() const;
    bool isValid() const;
    void clear();

    std::string getDebugString() const;
    std::string getCanonicalRepresentation() const;

    void setTable(const std::string &table);
    void setText(const std::string &text);
    void setTextIndex(unsigned long textIndex) const;

    bool localize(Unicode::String &result) const;
    Unicode::String localize() const;
    bool localize(Unicode::String &result, const Unicode::NarrowString &locale) const;
    Unicode::String localize(const Unicode::NarrowString &locale) const;

    static Unicode::String decodeString(const Unicode::String &str);
    static StringId decodeStringId(const Unicode::String &str);

private:
    std::string m_table;
    std::string m_text;
    mutable unsigned long m_textIndex;   // non-zero == a resolved index into the table
};

inline bool operator==(const StringId &lhs, const StringId &rhs)
{
    if (&lhs == &rhs)
        return true;
    if (lhs.m_table != rhs.m_table)
        return false;
    if (lhs.m_text != rhs.m_text)
        return false;
    if (lhs.m_text.empty() && lhs.m_textIndex != rhs.m_textIndex)
        return false;
    return true;
}

inline bool operator!=(const StringId &lhs, const StringId &rhs) { return !(lhs == rhs); }
inline int operator-(const StringId &lhs, const StringId &rhs) { return (lhs != rhs) ? 1 : 0; }

inline bool operator<(const StringId &lhs, const StringId &rhs)
{
    if (&lhs == &rhs)
        return false;
    if (lhs.m_table != rhs.m_table)
        return lhs.m_table < rhs.m_table;
    if (lhs.m_text != rhs.m_text)
        return lhs.m_text < rhs.m_text;
    if (lhs.m_text.empty() && lhs.m_textIndex != rhs.m_textIndex)
        return lhs.m_textIndex < rhs.m_textIndex;
    return false;
}

#endif
