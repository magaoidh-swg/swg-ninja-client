// UILowerString.h -- case-insensitive interned property/name key.
#ifndef SWG_CLIENT_UI_UILOWERSTRING_H
#define SWG_CLIENT_UI_UILOWERSTRING_H

#include <cstddef>
#include <cstdint>
#include <string>

class UILowerString
{
public:
    UILowerString() : m_hash(0) {}
    explicit UILowerString(const char *str) : m_hash(0) { set(str); }
    explicit UILowerString(const std::string &str) : m_hash(0) { set(str.c_str()); }

    bool operator==(const UILowerString &r) const { return m_hash == r.m_hash; }
    bool operator!=(const UILowerString &r) const { return m_hash != r.m_hash; }
    bool operator<(const UILowerString &r) const;

    const std::string &get() const;
    const char *c_str() const { return get().c_str(); }
    bool empty() const { return m_hash == 0; }
    uint32_t hash() const { return m_hash; }
    // true when the first character equals c (case-insensitive); an empty key matches c == 0
    bool startsWith(char c) const;
    // case-insensitive compare of the first n characters against str (empty key matches an empty/NULL str)
    bool equals(const char *str, size_t n) const;

    void set(const char *str);

    static uint32_t computeHash(const char *str);     // CRC over tolower()'d bytes
    static const UILowerString null;

private:
    uint32_t m_hash;
};

#endif
