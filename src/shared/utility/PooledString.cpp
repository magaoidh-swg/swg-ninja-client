// PooledString.cpp -- see PooledString.h.
#include "PooledString.h"

#include "ExitChain.h"
#include "Fatal.h"

#include <cstring>
#include <map>
#include <memory>

namespace
{
    // The original orders the pool by a byte-wise compare of the texts, the shorter one first on a common prefix
    struct TextLess
    {
        bool operator()(const std::string &a, const std::string &b) const
        {
            const size_t common = a.size() < b.size() ? a.size() : b.size();
            const int c = common ? std::memcmp(a.data(), b.data(), common) : 0;
            if (c != 0)
                return c < 0;
            return a.size() < b.size();
        }
    };

    struct Entry
    {
        Entry() : count(0) {}
        std::unique_ptr<std::string> text;   // the pooled std::string (node +0x10)
        int                          count;  // node +0x14
    };

    typedef std::map<std::string, Entry, TextLess> Pool;

    Pool *s_pool = nullptr;
    bool  s_installed = false;

    const std::string *addReference(const std::string &text)
    {
        Pool::iterator it = s_pool->find(text);
        if (it != s_pool->end())
        {
            ++it->second.count;
            return it->second.text.get();
        }
        Entry &entry = (*s_pool)[text];
        entry.text.reset(new std::string(text));
        entry.count = 1;
        return entry.text.get();
    }

    void releaseReference(const std::string *text)
    {
        if (!s_pool)
            return;   // PooledString::remove has run: the strings are gone (the original would read the freed pool; nothing to release here)
        Pool::iterator it = s_pool->find(*text);
        if (it == s_pool->end() || it->second.text.get() != text)
        {
            Fatal("Bad refcounting in PooledString");
            return;
        }
        if (--it->second.count == 0)
            s_pool->erase(it);
    }
}

void PooledString::install()
{
    s_pool = new Pool;
    ExitChain::add(&PooledString::remove, "PooledString", 0, false);
    s_installed = true;
}

// every string still pooled is destroyed, the tree is cleared and the pool deleted
void PooledString::remove()
{
    delete s_pool;
    s_pool = nullptr;
    s_installed = false;
}

std::vector<std::pair<std::string, int> > PooledString::getSnapshot()
{
    std::vector<std::pair<std::string, int> > result;
    if (s_pool)
        for (Pool::const_iterator it = s_pool->begin(); it != s_pool->end(); ++it)
            result.push_back(std::make_pair(it->first, it->second.count));
    return result;
}

bool PooledString::isInstalled() { return s_installed; }
size_t PooledString::getPoolSize() { return s_pool ? s_pool->size() : 0; }

PooledString::PooledString() : m_string(addReference(std::string())) {}
PooledString::PooledString(const PooledString &rhs) : m_string(addReference(*rhs.m_string)) {}
PooledString::PooledString(const std::string &s) : m_string(addReference(s)) {}
PooledString::PooledString(const char *s) : m_string(addReference(std::string(s))) {}
PooledString::~PooledString() { releaseReference(m_string); }

PooledString &PooledString::operator=(const PooledString &rhs)
{
    if (m_string != rhs.m_string)
    {
        releaseReference(m_string);
        m_string = addReference(*rhs.m_string);
    }
    return *this;
}

// an equal text keeps the held string
PooledString &PooledString::operator=(const std::string &s)
{
    if (*m_string != s)
    {
        releaseReference(m_string);
        m_string = addReference(s);
    }
    return *this;
}

PooledString &PooledString::operator=(const char *s)
{
    if (*m_string != s)
    {
        releaseReference(m_string);
        m_string = addReference(std::string(s));
    }
    return *this;
}

const std::string &PooledString::getString() const { return *m_string; }
bool PooledString::operator==(const PooledString &rhs) const { return m_string == rhs.m_string; }
bool PooledString::operator!=(const PooledString &rhs) const { return m_string != rhs.m_string; }
bool PooledString::operator<(const PooledString &rhs) const { return TextLess()(*m_string, *rhs.m_string); }

void PooledString::put(std::vector<uint8_t> &out) const
{
    const std::string &s = *m_string;
    if (s.size() < 0xffff)
    {
        const uint16_t length = static_cast<uint16_t>(s.size());
        out.push_back(static_cast<uint8_t>(length));
        out.push_back(static_cast<uint8_t>(length >> 8));
    }
    else
    {
        out.push_back(0xff);
        out.push_back(0xff);
        const uint32_t length = static_cast<uint32_t>(s.size());
        for (int i = 0; i < 4; ++i)
            out.push_back(static_cast<uint8_t>(length >> (8 * i)));
    }
    out.insert(out.end(), s.begin(), s.end());
}

bool PooledString::get(const uint8_t *&cursor, const uint8_t *end)
{
    const uint8_t *p = cursor;
    if (end - p < 2)
        return false;
    uint32_t length = static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8);
    p += 2;
    if (length == 0xffff)
    {
        if (end - p < 4)
            return false;
        length = static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) | (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
        p += 4;
    }
    if (static_cast<size_t>(end - p) < length)
        return false;
    *this = std::string(reinterpret_cast<const char *>(p), length);
    cursor = p + length;
    return true;
}
