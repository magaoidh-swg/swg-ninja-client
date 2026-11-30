// UILowerString.cpp -- see UILowerString.h.
#include "UILowerString.h"
#include "UIString.h"

#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace
{
    std::mutex &registryMutex() { static std::mutex m; return m; }
    std::unordered_map<uint32_t, std::string> &registry() { static std::unordered_map<uint32_t, std::string> r; return r; }
    const std::string &emptyString() { static const std::string s; return s; }

    // the per-thread cache of registered hashes ([ClientImprovements] smoothPlay) (direct mapped by the low bits of the CRC); allocated by a thread's first lookup, never freed
    // (a few threads use the UI's strings, 32 KB each)
    std::atomic<bool> s_threadCache{ false };
    struct CacheEntry
    {
        uint32_t hash;
        const std::string *value;
    };
    const uint32_t kCacheEntries = 4096;
    thread_local CacheEntry *t_cache = nullptr;

    CacheEntry &cacheEntry(uint32_t hash)
    {
        if (!t_cache)
            t_cache = new CacheEntry[kCacheEntries]();
        return t_cache[hash & (kCacheEntries - 1)];
    }

    // the registered string of `hash` (null when the hash is not registered), through the lock; a hit is remembered by the thread
    const std::string *lookUpAndCache(uint32_t hash)
    {
        const std::string *found = nullptr;
        {
            std::lock_guard<std::mutex> lock(registryMutex());
            const auto it = registry().find(hash);
            if (it != registry().end())
                found = &it->second;
        }
        if (found)
        {
            CacheEntry &entry = cacheEntry(hash);
            entry.hash = hash;
            entry.value = found;
        }
        return found;
    }

    // MSB-first CRC-32 table, polynomial 0x04C11DB7 (identical to the table at / sharedFoundation Crc).
    const uint32_t *crcTable()
    {
        static uint32_t table[256];
        static bool built = false;
        if (!built)
        {
            for (uint32_t i = 0; i < 256; ++i)
            {
                uint32_t c = i << 24;
                for (int k = 0; k < 8; ++k)
                    c = (c & 0x80000000u) ? ((c << 1) ^ 0x04C11DB7u) : (c << 1);
                table[i] = c;
            }
            built = true;
        }
        return table;
    }
}

const UILowerString UILowerString::null;

uint32_t UILowerString::computeHash(const char *str)
{
    if (!str || !*str)
        return 0;
    const uint32_t *table = crcTable();
    uint32_t crc = 0xffffffffu;
    for (; *str; ++str)
    {
        const uint32_t ch = static_cast<uint32_t>(UICType::toLower(static_cast<unsigned char>(*str)));
        crc = (crc << 8) ^ table[(ch & 0xffu) ^ (crc >> 24)];
    }
    return ~crc;
}

void UILowerString::setThreadCache(bool enabled) { s_threadCache = enabled; }
bool UILowerString::getThreadCache() { return s_threadCache.load(); }

void UILowerString::set(const char *str)
{
    m_hash = computeHash(str);
    if (m_hash != 0)
    {
        // a hash the thread saw registered keeps its first string, the emplace below would change nothing
        if (s_threadCache.load(std::memory_order_relaxed))
        {
            const CacheEntry &entry = cacheEntry(m_hash);
            if (entry.hash == m_hash && entry.value)
                return;
        }
        std::lock_guard<std::mutex> lock(registryMutex());
        registry().emplace(m_hash, std::string(str));   // first registration wins, original casing kept
    }
}

const std::string &UILowerString::get() const
{
    if (m_hash != 0 && s_threadCache.load(std::memory_order_relaxed))
    {
        // the thread's cache, then the registry (an unregistered hash is not cached: a later set may register it)
        const CacheEntry &entry = cacheEntry(m_hash);
        if (entry.hash == m_hash && entry.value)
            return *entry.value;
        const std::string *const found = lookUpAndCache(m_hash);
        return found ? *found : emptyString();
    }
    if (m_hash != 0)
    {
        std::lock_guard<std::mutex> lock(registryMutex());
        const auto it = registry().find(m_hash);
        if (it != registry().end())
            return it->second;
    }
    return emptyString();
}

bool UILowerString::operator<(const UILowerString &r) const
{
    const char *pa = get().c_str();
    const char *pb = r.get().c_str();
    for (;; ++pa, ++pb)
    {
        const unsigned ca = UICType::toLower(static_cast<unsigned char>(*pa));
        const unsigned cb = UICType::toLower(static_cast<unsigned char>(*pb));
        if (ca != cb)
            return ca < cb;
        if (ca == 0)
            return false;
    }
}

bool UILowerString::startsWith(char c) const
{
    if (m_hash == 0)
        return c == 0;
    return UICType::toLower(static_cast<unsigned char>(get()[0])) == UICType::toLower(static_cast<unsigned char>(c));
}

bool UILowerString::equals(const char *str, size_t n) const
{
    if (m_hash == 0)
        return !str || !*str;
    const std::string &s = get();
    for (size_t i = 0; i < n; ++i)
    {
        const unsigned ca = UICType::toLower(static_cast<unsigned char>(i < s.size() ? s[i] : 0));
        const unsigned cb = UICType::toLower(static_cast<unsigned char>(str[i]));
        if (ca != cb)
            return false;
        if (ca == 0)
            return true;
    }
    return true;
}
