// see ShaderCache.h.
// ShaderCache.cpp
//
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "ShaderCache.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace ShaderCache
{
    // ---- SHA-256 --------------------------------------------------------------------------------------------------------------------------------------------
    namespace
    {
        const uint32_t kRound[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
            0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
            0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u };

        inline uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

        double millisecondsSince(const LARGE_INTEGER &start)
        {
            LARGE_INTEGER now, frequency;
            QueryPerformanceCounter(&now);
            QueryPerformanceFrequency(&frequency);
            return static_cast<double>(now.QuadPart - start.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
        }

        LARGE_INTEGER counterNow()
        {
            LARGE_INTEGER t;
            QueryPerformanceCounter(&t);
            return t;
        }
    }

    bool Digest::operator==(const Digest &o) const { return std::memcmp(bytes, o.bytes, sizeof(bytes)) == 0; }
    bool Digest::operator<(const Digest &o) const { return std::memcmp(bytes, o.bytes, sizeof(bytes)) < 0; }

    Sha256::Sha256() : m_length(0), m_used(0)
    {
        static const uint32_t initial[8] = { 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };
        std::memcpy(m_state, initial, sizeof(m_state));
        std::memset(m_block, 0, sizeof(m_block));
    }

    void Sha256::compress(const uint8_t *block)
    {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = (static_cast<uint32_t>(block[4 * i]) << 24) | (static_cast<uint32_t>(block[4 * i + 1]) << 16) | (static_cast<uint32_t>(block[4 * i + 2]) << 8) |
                   static_cast<uint32_t>(block[4 * i + 3]);
        for (int i = 16; i < 64; ++i)
        {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = m_state[0], b = m_state[1], c = m_state[2], d = m_state[3], e = m_state[4], f = m_state[5], g = m_state[6], h = m_state[7];
        for (int i = 0; i < 64; ++i)
        {
            const uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const uint32_t choose = (e & f) ^ (~e & g);
            const uint32_t t1 = h + s1 + choose + kRound[i] + w[i];
            const uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const uint32_t t2 = s0 + majority;
            h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        m_state[0] += a; m_state[1] += b; m_state[2] += c; m_state[3] += d; m_state[4] += e; m_state[5] += f; m_state[6] += g; m_state[7] += h;
    }

    void Sha256::update(const void *data, size_t size)
    {
        const uint8_t *p = static_cast<const uint8_t *>(data);
        m_length += static_cast<uint64_t>(size);
        if (m_used)
        {
            const size_t take = std::min(size, sizeof(m_block) - m_used);
            std::memcpy(m_block + m_used, p, take);
            m_used += take;
            p += take;
            size -= take;
            if (m_used < sizeof(m_block))
                return;
            compress(m_block);
            m_used = 0;
        }
        while (size >= 64)
        {
            compress(p);
            p += 64;
            size -= 64;
        }
        if (size)
        {
            std::memcpy(m_block, p, size);
            m_used = size;
        }
    }

    Digest Sha256::finish()
    {
        const uint64_t bits = m_length * 8u;
        const uint8_t one = 0x80;
        update(&one, 1);
        const uint8_t zero = 0;
        while (m_used != 56)
            update(&zero, 1);
        uint8_t length[8];
        for (int i = 0; i < 8; ++i)
            length[i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
        update(length, 8);
        Digest d;
        for (int i = 0; i < 8; ++i)
            for (int k = 0; k < 4; ++k)
                d.bytes[4 * i + k] = static_cast<uint8_t>(m_state[i] >> (24 - 8 * k));
        return d;
    }

    Digest sha256(const void *data, size_t size)
    {
        Sha256 h;
        h.update(data, size);
        return h.finish();
    }

    std::string hex(const Digest &digest)
    {
        static const char digits[] = "0123456789abcdef";
        std::string text(64, '0');
        for (int i = 0; i < 32; ++i)
        {
            text[2 * i] = digits[digest.bytes[i] >> 4];
            text[2 * i + 1] = digits[digest.bytes[i] & 15];
        }
        return text;
    }

    bool fileDigest(const std::wstring &path, Digest &out, uint64_t *size)
    {
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        Sha256 h;
        std::vector<uint8_t> buffer(256u << 10);
        uint64_t total = 0;
        bool ok = true;
        for (;;)
        {
            DWORD read = 0;
            if (!ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr))
            {
                ok = false;
                break;
            }
            if (read == 0)
                break;
            h.update(buffer.data(), read);
            total += read;
        }
        CloseHandle(file);
        if (!ok)
            return false;
        out = h.finish();
        if (size)
            *size = total;
        return true;
    }

    // ---- keys -----------------------------------------------------------------------------------------------------------------------------------------------
    KeyBuilder::KeyBuilder(const char *purpose)
    {
        static const char domain[] = "SwgClientReconstructed shader cache";
        bytes(domain, sizeof(domain) - 1);
        number(kFormatVersion);
        text(purpose);
    }

    KeyBuilder &KeyBuilder::bytes(const void *data, size_t size)
    {
        const uint64_t length = static_cast<uint64_t>(size);
        uint8_t prefix[9];
        prefix[0] = 'b';
        for (int i = 0; i < 8; ++i)
            prefix[1 + i] = static_cast<uint8_t>(length >> (8 * i));
        m_hash.update(prefix, sizeof(prefix));
        if (size)
            m_hash.update(data, size);
        return *this;
    }

    KeyBuilder &KeyBuilder::text(const char *s)
    {
        if (!s)
        {
            const uint8_t null = 'n';
            m_hash.update(&null, 1);
            return *this;
        }
        return bytes(s, std::strlen(s));
    }

    KeyBuilder &KeyBuilder::number(uint64_t value)
    {
        uint8_t field[9];
        field[0] = 'u';
        for (int i = 0; i < 8; ++i)
            field[1 + i] = static_cast<uint8_t>(value >> (8 * i));
        m_hash.update(field, sizeof(field));
        return *this;
    }

    KeyBuilder &KeyBuilder::digest(const Digest &d) { return bytes(d.bytes, sizeof(d.bytes)); }

    Digest KeyBuilder::finish() { return m_hash.finish(); }

    Digest compilerIdentityKey(const Digest &compilerFile) { return KeyBuilder("compiler").digest(compilerFile).finish(); }

    Digest inProcessCompilerIdentityKey(const Digest &compilerFile, unsigned kind, unsigned sourceAdaptationRevision)
    {
        return KeyBuilder("compiler in process").digest(compilerFile).number(kind).number(sourceAdaptationRevision).finish();
    }

    Digest vertexProgramKey(const Digest *identity, uint32_t kind, uint64_t floatingPointState, const char *source, unsigned length, const MacroList &macros,
                            const char *profile, const char *entryPoint)
    {
        KeyBuilder key("vertex program");
        if (identity)
            key.digest(*identity);
        else
            key.text(nullptr);
        key.number(kind).number(floatingPointState).bytes(source, length).text(profile).text(entryPoint).number(0);       // flags 0
        size_t count = 0;
        while (count < macros.size() && macros[count].first)
            ++count;
        key.number(count);
        for (size_t i = 0; i < count; ++i)
            key.text(macros[i].first).text(macros[i].second);
        return key.finish();
    }

    Digest skinnedVariantKey(const Digest *identity, uint64_t floatingPointState, const uint32_t *tokens, size_t count, unsigned layoutKey, int paletteBase,
                             int paletteBones)
    {
        KeyBuilder key("skinned variant");
        if (identity)
            key.digest(*identity);
        else
            key.text(nullptr);
        key.number(floatingPointState).bytes(tokens, count * sizeof(uint32_t)).number(layoutKey).number(static_cast<uint64_t>(static_cast<uint32_t>(paletteBase)))
            .number(static_cast<uint64_t>(static_cast<uint32_t>(paletteBones)));
        return key.finish();
    }

    // ---- entries --------------------------------------------------------------------------------------------------------------------------------------------
    bool plausibleShaderTokens(const uint32_t *tokens, size_t count, bool vertexShader)
    {
        if (!tokens || count < 2)
            return false;
        if ((tokens[0] & 0xffff0000u) != (vertexShader ? 0xfffe0000u : 0xffff0000u))
            return false;
        return tokens[count - 1] == 0x0000ffffu;
    }

    namespace
    {
        const char kMagic[8] = { 'S', 'W', 'G', 'S', 'H', 'C', '\r', '\n' };
        const uint32_t kMaximumIncludes = 256;
        const uint32_t kMaximumNameLength = 1024;
        const uint32_t kMaximumTokens = 65536;
        const uint32_t kMaximumNoteLength = 4096;

        void putU32(std::vector<uint8_t> &out, uint32_t v)
        {
            for (int i = 0; i < 4; ++i)
                out.push_back(static_cast<uint8_t>(v >> (8 * i)));
        }

        struct Reader
        {
            const uint8_t *data;
            size_t size;
            size_t at;
            bool u32(uint32_t &v)
            {
                if (size - at < 4)
                    return false;
                v = static_cast<uint32_t>(data[at]) | (static_cast<uint32_t>(data[at + 1]) << 8) | (static_cast<uint32_t>(data[at + 2]) << 16) |
                    (static_cast<uint32_t>(data[at + 3]) << 24);
                at += 4;
                return true;
            }
            bool take(void *out, size_t n)
            {
                if (size - at < n)
                    return false;
                if (n)
                    std::memcpy(out, data + at, n);
                at += n;
                return true;
            }
        };
    }

    std::vector<uint8_t> serialize(const Digest &key, const Entry &entry)
    {
        std::vector<uint8_t> out;
        out.reserve(64 + entry.tokens.size() * 4 + entry.includes.size() * 64 + entry.note.size() + 32);
        out.insert(out.end(), kMagic, kMagic + sizeof(kMagic));
        putU32(out, kFormatVersion);
        putU32(out, entry.kind);
        out.insert(out.end(), key.bytes, key.bytes + sizeof(key.bytes));
        putU32(out, static_cast<uint32_t>(entry.includes.size()));
        putU32(out, static_cast<uint32_t>(entry.tokens.size()));
        putU32(out, static_cast<uint32_t>(entry.note.size()));
        putU32(out, 0);
        for (size_t i = 0; i < entry.includes.size(); ++i)
        {
            const IncludeRecord &r = entry.includes[i];
            putU32(out, static_cast<uint32_t>(r.name.size()));
            out.insert(out.end(), r.name.begin(), r.name.end());
            putU32(out, r.type);
            putU32(out, r.length);
            out.insert(out.end(), r.digest.bytes, r.digest.bytes + sizeof(r.digest.bytes));
        }
        for (size_t i = 0; i < entry.tokens.size(); ++i)
            putU32(out, entry.tokens[i]);
        out.insert(out.end(), entry.note.begin(), entry.note.end());
        const Digest integrity = sha256(out.data(), out.size());
        out.insert(out.end(), integrity.bytes, integrity.bytes + sizeof(integrity.bytes));
        return out;
    }

    bool deserialize(const Digest &key, const uint8_t *data, size_t size, Entry &out, std::string &why)
    {
        if (!data || size < 64 + 32)
        {
            why = "too short";
            return false;
        }
        if (size > kMaximumEntryBytes)
        {
            why = "too large";
            return false;
        }
        if (std::memcmp(data, kMagic, sizeof(kMagic)) != 0)
        {
            why = "bad magic";
            return false;
        }
        const Digest integrity = sha256(data, size - 32);
        if (std::memcmp(integrity.bytes, data + size - 32, 32) != 0)
        {
            why = "content hash mismatch";
            return false;
        }
        Reader r = { data, size - 32, sizeof(kMagic) };
        uint32_t version = 0, kind = 0, includes = 0, tokens = 0, noteLength = 0, reserved = 0;
        Digest stored;
        if (!r.u32(version) || !r.u32(kind) || !r.take(stored.bytes, sizeof(stored.bytes)) || !r.u32(includes) || !r.u32(tokens) || !r.u32(noteLength) || !r.u32(reserved))
        {
            why = "truncated header";
            return false;
        }
        if (version != kFormatVersion)
        {
            why = "old format version";
            return false;
        }
        if (stored != key)
        {
            why = "key mismatch";
            return false;
        }
        if (kind < kAssembledVertexProgram || kind > kSkinnedVertexProgram || includes > kMaximumIncludes || tokens > kMaximumTokens || noteLength > kMaximumNoteLength ||
            reserved != 0)
        {
            why = "bad header values";
            return false;
        }
        Entry e;
        e.kind = kind;
        e.includes.resize(includes);
        for (uint32_t i = 0; i < includes; ++i)
        {
            IncludeRecord &rec = e.includes[i];
            uint32_t nameLength = 0;
            if (!r.u32(nameLength) || nameLength > kMaximumNameLength)
            {
                why = "bad include name";
                return false;
            }
            rec.name.resize(nameLength);
            if (!r.take(nameLength ? &rec.name[0] : nullptr, nameLength) || !r.u32(rec.type) || !r.u32(rec.length) || !r.take(rec.digest.bytes, sizeof(rec.digest.bytes)))
            {
                why = "truncated include";
                return false;
            }
        }
        e.tokens.resize(tokens);
        for (uint32_t i = 0; i < tokens; ++i)
            if (!r.u32(e.tokens[i]))
            {
                why = "truncated tokens";
                return false;
            }
        e.note.resize(noteLength);
        if (!r.take(noteLength ? &e.note[0] : nullptr, noteLength))
        {
            why = "truncated note";
            return false;
        }
        if (r.at != r.size)
        {
            why = "trailing bytes";
            return false;
        }
        if (!e.tokens.empty() && !plausibleShaderTokens(e.tokens.data(), e.tokens.size(), true))
        {
            why = "not a vertex shader token stream";
            return false;
        }
        if (e.tokens.empty() && kind != kSkinnedVertexProgram)
        {
            why = "no tokens";
            return false;
        }
        out = std::move(e);
        return true;
    }

    // ---- the directory --------------------------------------------------------------------------------------------------------------------------------------
    namespace
    {
        std::wstring environment(const wchar_t *name)
        {
            wchar_t buffer[1024];
            const DWORD n = GetEnvironmentVariableW(name, buffer, static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0])));
            if (n == 0 || n >= sizeof(buffer) / sizeof(buffer[0]))
                return std::wstring();
            return std::wstring(buffer, n);
        }

        bool createDirectories(const std::wstring &path)
        {
            if (path.empty())
                return false;
            const DWORD attributes = GetFileAttributesW(path.c_str());
            if (attributes != INVALID_FILE_ATTRIBUTES)
                return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            const size_t slash = path.find_last_of(L"\\/");
            if (slash != std::wstring::npos && slash > 0 && path[slash - 1] != L':')
                createDirectories(path.substr(0, slash));
            if (CreateDirectoryW(path.c_str(), nullptr))
                return true;
            return GetLastError() == ERROR_ALREADY_EXISTS;
        }

        uint64_t fileTimeValue(const FILETIME &t) { return (static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime; }

        uint64_t nowFileTime()
        {
            FILETIME t;
            GetSystemTimeAsFileTime(&t);
            return fileTimeValue(t);
        }

        const uint64_t kFileTimeHour = 36000000000ull;        // 100 ns units
        const uint64_t kFileTimeDay = 24 * kFileTimeHour;

        bool isEntryName(const wchar_t *name)
        {
            const size_t n = std::wcslen(name);
            return n == 68 && std::wcscmp(name + 64, L".vsc") == 0;
        }
        bool isTemporaryName(const wchar_t *name)
        {
            const size_t n = std::wcslen(name);
            return n > 68 && name[64] == L'.' && std::wcscmp(name + n - 4, L".tmp") == 0;
        }

        // the key of an entry file's name (64 lower case hex digits)
        bool keyOfName(const wchar_t *name, Digest &out)
        {
            for (int i = 0; i < 32; ++i)
            {
                int value = 0;
                for (int k = 0; k < 2; ++k)
                {
                    const wchar_t c = name[2 * i + k];
                    int digit = -1;
                    if (c >= L'0' && c <= L'9') digit = c - L'0';
                    else if (c >= L'a' && c <= L'f') digit = c - L'a' + 10;
                    if (digit < 0)
                        return false;
                    value = value * 16 + digit;
                }
                out.bytes[i] = static_cast<uint8_t>(value);
            }
            return true;
        }
    }

    std::wstring defaultDirectory()
    {
        const std::wstring overridden = environment(L"SWG_SHADER_CACHE_DIR");
        if (!overridden.empty())
            return overridden;
        const std::wstring local = environment(L"LOCALAPPDATA");
        if (local.empty())
            return std::wstring();
        return local + L"\\SwgClientReconstructed\\ShaderCache";
    }

    // ---- Store ----------------------------------------------------------------------------------------------------------------------------------------------
    Store::Store()
        : m_asynchronous(false), m_writerRunning(false), m_writerBusy(false), m_writerModule(nullptr), m_idle(CreateEventW(nullptr, TRUE, TRUE, nullptr)),
          m_filesAtOpen(0), m_bytesAtOpen(0), m_maximumDiskBytes(kDefaultMaximumDiskBytes), m_maximumMemoryBytes(kDefaultMaximumMemoryBytes), m_memoryBytes(0),
          m_useCounter(0), m_trimmed(false)
    {
    }

    Store::~Store()
    {
        flush(INFINITE);
        close();
        if (m_idle)
            CloseHandle(m_idle);
    }

    bool Store::open(const std::wstring &directory, uint64_t maximumDiskBytes, size_t maximumMemoryBytes)
    {
        flush(INFINITE);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_maximumDiskBytes = maximumDiskBytes;
        m_maximumMemoryBytes = maximumMemoryBytes;
        m_trimmed = false;
        m_directory.clear();
        m_onDisk.clear();
        m_filesAtOpen = 0;
        m_bytesAtOpen = 0;
        if (directory.empty())
            return true;
        if (!createDirectories(directory))
            return false;
        m_directory = directory;
        // the index: the entry files there now
        WIN32_FIND_DATAW data;
        HANDLE find = FindFirstFileExW((directory + L"\\*.vsc").c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (find != INVALID_HANDLE_VALUE)
        {
            do
            {
                Digest key;
                if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && isEntryName(data.cFileName) && keyOfName(data.cFileName, key))
                {
                    m_onDisk.insert(key);
                    ++m_filesAtOpen;
                    m_bytesAtOpen += (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
                }
            } while (FindNextFileW(find, &data));
            FindClose(find);
        }
        return true;
    }

    void Store::indexedAtOpen(unsigned &files, uint64_t &bytes) const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        files = m_filesAtOpen;
        bytes = m_bytesAtOpen;
    }

    void Store::close()
    {
        flush(INFINITE);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_memory.clear();
        m_memoryBytes = 0;
        m_directory.clear();
        m_onDisk.clear();
    }

    bool Store::hasDisk() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return !m_directory.empty();
    }

    std::wstring Store::entryPath(const Digest &key) const
    {
        const std::string name = hex(key);
        return m_directory + L"\\" + std::wstring(name.begin(), name.end()) + L".vsc";
    }

    StoreStatistics Store::statistics() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_statistics;
    }

    void Store::putMemoryLocked(const Digest &key, const std::shared_ptr<const Entry> &entry, uint64_t verifiedGeneration)
    {
        size_t bytes = 64 + entry->tokens.size() * 4 + entry->note.size();
        for (size_t i = 0; i < entry->includes.size(); ++i)
            bytes += 48 + entry->includes[i].name.size();
        std::map<Digest, MemoryEntry>::iterator existing = m_memory.find(key);
        if (existing != m_memory.end())
        {
            m_memoryBytes -= existing->second.bytes;
            m_memory.erase(existing);
        }
        // the bound: the least recently used entries go (rare: the install's programs with every variant take a few MB)
        while (!m_memory.empty() && m_memoryBytes + bytes > m_maximumMemoryBytes)
        {
            std::map<Digest, MemoryEntry>::iterator oldest = m_memory.begin();
            for (std::map<Digest, MemoryEntry>::iterator it = m_memory.begin(); it != m_memory.end(); ++it)
                if (it->second.lastUse < oldest->second.lastUse)
                    oldest = it;
            m_memoryBytes -= oldest->second.bytes;
            m_memory.erase(oldest);
            ++m_statistics.memoryEvictions;
        }
        MemoryEntry &m = m_memory[key];
        m.entry = entry;
        m.verifiedGeneration = verifiedGeneration;
        m.bytes = bytes;
        m.lastUse = ++m_useCounter;
        m_memoryBytes += bytes;
    }

    bool Store::readDiskLocked(const Digest &key, Entry &out)
    {
        if (m_directory.empty())
            return false;
        const LARGE_INTEGER started = counterNow();
        const std::wstring path = entryPath(key);
        HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
        {
            m_statistics.readMs += millisecondsSince(started);
            return false;
        }
        BY_HANDLE_FILE_INFORMATION information = {};
        const bool haveInformation = GetFileInformationByHandle(file, &information) != 0;
        LARGE_INTEGER size = {};
        bool ok = GetFileSizeEx(file, &size) != 0;
        std::vector<uint8_t> bytes;
        std::string why;
        if (!ok || size.QuadPart <= 0 || static_cast<uint64_t>(size.QuadPart) > kMaximumEntryBytes)
        {
            ok = false;
            why = "bad file size";
        }
        else
        {
            bytes.resize(static_cast<size_t>(size.QuadPart));
            DWORD read = 0;
            ok = ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr) != 0 && read == bytes.size();
            if (!ok)
                why = "read failed";
        }
        CloseHandle(file);
        if (ok)
            ok = deserialize(key, bytes.data(), bytes.size(), out, why);
        if (!ok)
        {
            ++m_statistics.rejected;
            m_statistics.lastRejection = why;
        }
        else if (haveInformation && nowFileTime() > fileTimeValue(information.ftLastWriteTime) + kFileTimeDay)
        {
            // the size bound removes the least recently written entries first: an entry in use is marked again once a day
            HANDLE touch = CreateFileW(path.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
            if (touch != INVALID_HANDLE_VALUE)
            {
                FILETIME now;
                GetSystemTimeAsFileTime(&now);
                SetFileTime(touch, nullptr, nullptr, &now);
                CloseHandle(touch);
            }
        }
        m_statistics.readMs += millisecondsSince(started);
        return ok;
    }

    namespace
    {
        // one entry file: written to a temporary file of its own, renamed over the entry's name
        bool writeEntryFile(const std::wstring &path, const Digest &key, const Entry &entry)
        {
            static volatile LONG s_counter = 0;
            const std::vector<uint8_t> bytes = serialize(key, entry);
            wchar_t suffix[64];
            _snwprintf(suffix, sizeof(suffix) / sizeof(suffix[0]) - 1, L".%lu-%lu.tmp", GetCurrentProcessId(), static_cast<unsigned long>(InterlockedIncrement(&s_counter)));
            suffix[sizeof(suffix) / sizeof(suffix[0]) - 1] = 0;
            const std::wstring temporary = path.substr(0, path.size() - 4) + suffix;
            bool ok = false;
            HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file != INVALID_HANDLE_VALUE)
            {
                DWORD written = 0;
                ok = WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr) != 0 && written == bytes.size();
                CloseHandle(file);
                // the rename is atomic: a reader sees the old entry, no entry, or the whole new one.  Another client may have put the same entry there a moment
                // ago (the same bytes); when the rename fails the temporary file goes and the entry that is there stays.
                if (ok)
                    ok = MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
                if (!ok)
                    DeleteFileW(temporary.c_str());
            }
            return ok;
        }

        const int s_moduleAnchor = 0;          // an address inside the module this library is linked into (the writer thread keeps it loaded)

        // the size bound of a directory (Store::trimDisk); the number of files deleted
        unsigned trimDirectory(const std::wstring &directory, uint64_t maximumBytes);
    }

    bool Store::writeDiskLocked(const Digest &key, const Entry &entry)
    {
        if (m_directory.empty())
            return false;
        const LARGE_INTEGER started = counterNow();
        if (!m_trimmed)
        {
            m_trimmed = true;
            trimDiskLocked();
        }
        const bool ok = writeEntryFile(entryPath(key), key, entry);
        if (ok)
        {
            ++m_statistics.stored;
            m_onDisk.insert(key);
        }
        else
            ++m_statistics.storeFailures;
        m_statistics.writeMs += millisecondsSince(started);
        return ok;
    }

    void Store::setAsynchronousWrites(bool asynchronous)
    {
        if (!asynchronous)
            flush(INFINITE);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_asynchronous = asynchronous;
    }

    bool Store::flush(unsigned long timeoutMs)
    {
        HANDLE idle = nullptr;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (!m_writerRunning)
                return true;
            idle = m_idle;
        }
        return WaitForSingleObject(idle, timeoutMs) == WAIT_OBJECT_0;
    }

    unsigned Store::pendingWrites() const
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        return static_cast<unsigned>(m_queue.size()) + (m_writerBusy ? 1u : 0u);
    }

    // the writer thread: takes the queued entries one by one (the files are written without the lock: find / put of the main thread never wait for the disk), and
    // ends when the queue is empty.  It holds a reference of its module while it runs -- the plugin can be unloaded (FreeLibrary) right after its remove, and the
    // thread then unloads it when it is done (FreeLibraryAndExitThread) instead of returning into an unloaded image.
    unsigned long __stdcall Store::writerMain(void *parameter)
    {
        Store *const store = static_cast<Store *>(parameter);
        HMODULE module = nullptr;
        HANDLE idle = nullptr;
        bool trim = false;
        std::wstring directory;
        uint64_t maximum = 0;
        {
            std::lock_guard<std::mutex> lock(store->m_mutex);
            module = static_cast<HMODULE>(store->m_writerModule);
            idle = store->m_idle;
            directory = store->m_directory;
            maximum = store->m_maximumDiskBytes;
            trim = !store->m_trimmed;
            store->m_trimmed = true;
        }
        if (trim && !directory.empty())
        {
            const unsigned trimmed = trimDirectory(directory, maximum);
            std::lock_guard<std::mutex> lock(store->m_mutex);
            store->m_statistics.trimmedFiles += trimmed;
        }
        for (;;)
        {
            std::pair<Digest, Entry> job;
            std::wstring path;
            {
                std::lock_guard<std::mutex> lock(store->m_mutex);
                if (store->m_queue.empty() || store->m_directory.empty())
                {
                    store->m_queue.clear();
                    store->m_writerRunning = false;
                    store->m_writerBusy = false;
                    // signalled under the lock: a put that starts the next writer (queueWriteLocked: ResetEvent under the same lock) right after this cannot
                    // have its "busy" state overwritten by this thread's late SetEvent (flush would then return while that writer still writes)
                    SetEvent(idle);
                    break;
                }
                job = std::move(store->m_queue.front());
                store->m_queue.pop_front();
                store->m_writerBusy = true;
                path = store->entryPath(job.first);
            }
            const LARGE_INTEGER started = counterNow();
            const bool ok = writeEntryFile(path, job.first, job.second);
            const double ms = millisecondsSince(started);
            std::lock_guard<std::mutex> lock(store->m_mutex);
            if (ok)
            {
                ++store->m_statistics.stored;
                store->m_onDisk.insert(job.first);
            }
            else
                ++store->m_statistics.storeFailures;
            store->m_statistics.writeMs += ms;
            store->m_writerBusy = false;
        }
        // nothing of the store is touched after the lock above is released: its destructor waits for the event and may run at once
        if (module)
            FreeLibraryAndExitThread(module, 0);
        return 0;
    }

    void Store::queueWriteLocked(const Digest &key, const Entry &entry)
    {
        if (m_queue.size() >= kMaximumQueuedWrites)
        {
            ++m_statistics.storeFailures;                // the disk is far behind: this entry is built again next time
            return;
        }
        m_queue.push_back(std::make_pair(key, entry));
        if (m_writerRunning)
            return;
        HMODULE module = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCWSTR>(&s_moduleAnchor), &module);     // a reference of its own
        ResetEvent(m_idle);
        m_writerModule = module;
        m_writerRunning = true;
        HANDLE thread = CreateThread(nullptr, 0, &Store::writerMain, this, 0, nullptr);
        if (thread)
        {
            SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);
            CloseHandle(thread);
            return;
        }
        // no thread: write here
        m_writerRunning = false;
        if (module)
            FreeLibrary(module);
        SetEvent(m_idle);
        while (!m_queue.empty())
        {
            const std::pair<Digest, Entry> job = std::move(m_queue.front());
            m_queue.pop_front();
            writeDiskLocked(job.first, job.second);
        }
    }

    Store::Found Store::find(const Digest &key, std::shared_ptr<const Entry> &out, uint64_t *verifiedGeneration)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::map<Digest, MemoryEntry>::iterator found = m_memory.find(key);
        if (found != m_memory.end())
        {
            found->second.lastUse = ++m_useCounter;
            out = found->second.entry;
            if (verifiedGeneration)
                *verifiedGeneration = found->second.verifiedGeneration;
            ++m_statistics.memoryHits;
            return kMemory;
        }
        Entry entry;
        if (!m_onDisk.count(key))
        {
            ++m_statistics.misses;                         // not in the directory's index: no disk access
            return kNone;
        }
        if (readDiskLocked(key, entry))
        {
            std::shared_ptr<const Entry> shared = std::shared_ptr<const Entry>(std::make_shared<Entry>(std::move(entry)));
            putMemoryLocked(key, shared, 0);
            out = shared;
            if (verifiedGeneration)
                *verifiedGeneration = 0;
            ++m_statistics.diskHits;
            return kDisk;
        }
        m_onDisk.erase(key);                               // gone (trimmed) or not usable: written again by the next put
        ++m_statistics.misses;
        return kNone;
    }

    Store::Found Store::findMemory(const Digest &key, std::shared_ptr<const Entry> &out, uint64_t *verifiedGeneration)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::map<Digest, MemoryEntry>::iterator found = m_memory.find(key);
        if (found == m_memory.end())
        {
            ++m_statistics.misses;
            return kNone;
        }
        found->second.lastUse = ++m_useCounter;
        out = found->second.entry;
        if (verifiedGeneration)
            *verifiedGeneration = found->second.verifiedGeneration;
        ++m_statistics.memoryHits;
        return kMemory;
    }

    void Store::markVerified(const Digest &key, uint64_t generation)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::map<Digest, MemoryEntry>::iterator found = m_memory.find(key);
        if (found != m_memory.end())
            found->second.verifiedGeneration = generation;
    }

    void Store::forget(const Digest &key)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        std::map<Digest, MemoryEntry>::iterator found = m_memory.find(key);
        if (found != m_memory.end())
        {
            m_memoryBytes -= found->second.bytes;
            m_memory.erase(found);
        }
    }

    void Store::put(const Digest &key, const Entry &entry)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        putMemoryLocked(key, std::shared_ptr<const Entry>(std::make_shared<Entry>(entry)), 0);
        if (m_directory.empty())
            return;
        if (m_asynchronous)
            queueWriteLocked(key, entry);
        else
            writeDiskLocked(key, entry);
    }

    void Store::putMemory(const Digest &key, const Entry &entry)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        putMemoryLocked(key, std::shared_ptr<const Entry>(std::make_shared<Entry>(entry)), 0);
    }

    void Store::trimDisk()
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        trimDiskLocked();
    }

    void Store::trimDiskLocked()
    {
        if (!m_directory.empty())
            m_statistics.trimmedFiles += trimDirectory(m_directory, m_maximumDiskBytes);
    }

    namespace
    {
        unsigned trimDirectory(const std::wstring &directory, uint64_t maximumBytes)
        {
            struct File
            {
                std::wstring name;
                uint64_t bytes;
                uint64_t written;
            };
            std::vector<File> entries;
            uint64_t total = 0;
            unsigned deleted = 0;
            const uint64_t now = nowFileTime();
            WIN32_FIND_DATAW data;
            HANDLE find = FindFirstFileExW((directory + L"\\*").c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
            if (find == INVALID_HANDLE_VALUE)
                return 0;
            do
            {
                if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
                    continue;
                const uint64_t bytes = (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
                const uint64_t written = fileTimeValue(data.ftLastWriteTime);
                if (isEntryName(data.cFileName))
                {
                    entries.push_back(File{ data.cFileName, bytes, written });
                    total += bytes;
                }
                else if (isTemporaryName(data.cFileName) && now > written + kFileTimeHour)
                {
                    if (DeleteFileW((directory + L"\\" + data.cFileName).c_str()))
                        ++deleted;
                }
            } while (FindNextFileW(find, &data));
            FindClose(find);
            if (total <= maximumBytes)
                return deleted;
            std::sort(entries.begin(), entries.end(), [](const File &a, const File &b) { return a.written < b.written; });
            const uint64_t target = maximumBytes / 4 * 3;
            for (size_t i = 0; i < entries.size() && total > target; ++i)
            {
                if (DeleteFileW((directory + L"\\" + entries[i].name).c_str()))
                {
                    total -= entries[i].bytes;
                    ++deleted;
                }
            }
            return deleted;
        }
    }

    void Store::diskUsage(unsigned &files, uint64_t &bytes) const
    {
        files = 0;
        bytes = 0;
        std::wstring directory;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            directory = m_directory;
        }
        if (directory.empty())
            return;
        WIN32_FIND_DATAW data;
        HANDLE find = FindFirstFileExW((directory + L"\\*.vsc").c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (find == INVALID_HANDLE_VALUE)
            return;
        do
        {
            if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && isEntryName(data.cFileName))
            {
                ++files;
                bytes += (static_cast<uint64_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
            }
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
}
