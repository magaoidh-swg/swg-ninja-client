// PooledString
// PooledString.h -- an interned, reference-counted string.
//
#ifndef SWG_UTILITY_POOLEDSTRING_H
#define SWG_UTILITY_POOLEDSTRING_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "../foundation/LayoutAssert.h"   // SWG_ORIGINAL_LAYOUT / SWG_PORTABLE_LAYOUT

class PooledString
{
public:
    static void install();
    static void remove();                        // the ExitChain callback
    static bool isInstalled();
    // Diagnostic / test helper (not in the original): every pooled text with its reference count, in the pool's order
    static std::vector<std::pair<std::string, int> > getSnapshot();
    static size_t getPoolSize();                 // number of distinct strings in the pool (the tree's count at pool + 4)

    PooledString();
    PooledString(const PooledString &rhs);
    explicit PooledString(const std::string &s);
    PooledString(const char *s);
    ~PooledString();                             // on the held string

    PooledString &operator=(const PooledString &rhs);
    PooledString &operator=(const std::string &s);
    PooledString &operator=(const char *s);

    const std::string &getString() const;
    bool operator==(const PooledString &rhs) const;
    bool operator!=(const PooledString &rhs) const;
    bool operator<(const PooledString &rhs) const;

    // appends the length (uint16, or 0xffff and a uint32 when the text has 0xffff bytes or more) and the bytes, little endian
    void put(std::vector<uint8_t> &out) const;
    // reads what put wrote at `cursor` (advanced); false (nothing changed) when the buffer ends early
    bool get(const uint8_t *&cursor, const uint8_t *end);

private:
    const std::string *m_string;                 // +0
};

SWG_ORIGINAL_LAYOUT(sizeof(PooledString) == 4, "PooledString is one pointer");

#endif
