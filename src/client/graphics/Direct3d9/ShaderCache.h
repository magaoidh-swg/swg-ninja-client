// the compiled vertex programs of recon_s207_r.dll kept on disk.
// ShaderCache.h
//
#pragma once

#include <float.h>                // _MCW_PC / _MCW_RC / _MCW_IC / _MCW_DN (floatingPointStateKey)
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ShaderCache
{
    // ---- SHA-256 (FIPS 180-4) -------------------------------------------------------------------------------------------------------------------------------
    struct Digest
    {
        uint8_t bytes[32] = {};
        bool operator==(const Digest &o) const;
        bool operator!=(const Digest &o) const { return !(*this == o); }
        bool operator<(const Digest &o) const;
    };

    class Sha256
    {
    public:
        Sha256();
        void update(const void *data, size_t size);
        Digest finish();

    private:
        void compress(const uint8_t *block);
        uint32_t m_state[8];
        uint64_t m_length;
        uint8_t m_block[64];
        size_t m_used;
    };

    Digest sha256(const void *data, size_t size);
    std::string hex(const Digest &digest);
    // SHA-256 of a whole file (false when it cannot be read)
    bool fileDigest(const std::wstring &path, Digest &out, uint64_t *size = nullptr);

    // ---- keys -----------------------------------------------------------------------------------------------------------------------------------------------
    // Every field is length prefixed (no two different field lists give the same byte stream); the purpose names what the key is for.
    class KeyBuilder
    {
    public:
        explicit KeyBuilder(const char *purpose);
        KeyBuilder &bytes(const void *data, size_t size);
        KeyBuilder &text(const char *s);                 // NULL is a field of its own (not the same as "")
        KeyBuilder &number(uint64_t value);
        KeyBuilder &digest(const Digest &d);
        Digest finish();

    private:
        Sha256 m_hash;
    };

    // ---- entries --------------------------------------------------------------------------------------------------------------------------------------------
    enum Kind : uint32_t
    {
        kAssembledVertexProgram = 1,     // "//asm": ShaderAssembler
        kCompiledVertexProgram = 2,      // "//hlsl": D3DXCompileShader of the original s207_r.dll
        kSkinnedVertexProgram = 3,       // SkinningShaderRewriter output (tokens empty: the rewriter refused; note = its reason)
    };

    // The key of a vertex program build: who builds it (identity: a digest of the compiler / assembler; NULL is a key of its own), the kind, the floating point
    // control state of the thread (the HLSL compiler folds constants on the x87), the source text, the profile, the entry point (NULL for the assembler), the
    // flags (0) and the macro array as the compiler gets it, up to its entry with a NULL name.  The include files are not part of the key: an entry records the
    // files the build read, and its user checks them (Entry::includes).
    typedef std::vector<std::pair<const char *, const char *>> MacroList;
    // the two key parts every "//hlsl" key builder composes the same way -- the plugin (Direct3d9ShaderBuild.cpp, x86 and x64) and
    // the x86 helper's prewarm (src/tools/hlslHelper) -- so the helper fills exactly the entries the plugin looks up.
    //   floatingPointStateKey: the x87 half (C runtime encoding: precision, rounding, infinity control) and the SSE half (rounding, denormals) of the thread
    //   compilerIdentityKey:   the identity of the "//hlsl" compiler from the SHA-256 of the s207_r.dll file whose D3DXCompileShader runs
    inline uint64_t floatingPointStateKey(unsigned x87, unsigned sse)
    {
        return (static_cast<uint64_t>(x87 & (_MCW_PC | _MCW_RC | _MCW_IC)) << 32) | (sse & (_MCW_RC | _MCW_DN));
    }
    Digest compilerIdentityKey(const Digest &compilerFile);
    // the identity of a 64-bit compiler dll called in process ([ClientImprovements] hlslInProcess): its file, the interface it is called through (HlslInProcess::Kind)
    // and the revision of the source rewriting it is given.  Never equal to a compilerIdentityKey: the two compilers' entries do not mix.
    Digest inProcessCompilerIdentityKey(const Digest &compilerFile, unsigned kind, unsigned sourceAdaptationRevision);
    Digest vertexProgramKey(const Digest *identity, uint32_t kind, uint64_t floatingPointState, const char *source, unsigned length, const MacroList &macros,
                            const char *profile, const char *entryPoint);
    // The key of a GPU skinning variant: the rewriter's identity, the plain program's token stream, the layout key and the palette range.
    Digest skinnedVariantKey(const Digest *identity, uint64_t floatingPointState, const uint32_t *tokens, size_t count, unsigned layoutKey, int paletteBase,
                             int paletteBones);

    struct IncludeRecord
    {
        std::string name;                // as the compiler / assembler asked the include handler for it
        uint32_t type = 0;               // the handler's include type argument
        uint32_t length = 0;
        Digest digest;                   // SHA-256 of the content
    };

    struct Entry
    {
        uint32_t kind = 0;
        std::vector<IncludeRecord> includes;
        std::vector<uint32_t> tokens;
        std::string note;
    };

    // a token stream a vertex (pixel) shader creation can take: a vs (ps) version token first, the end token 0x0000FFFF last
    bool plausibleShaderTokens(const uint32_t *tokens, size_t count, bool vertexShader);

    // the bytes of an entry file / the entry of such bytes (false + why: the bytes do not verify against the key, the sizes, the format or the SHA-256)
    std::vector<uint8_t> serialize(const Digest &key, const Entry &entry);
    bool deserialize(const Digest &key, const uint8_t *data, size_t size, Entry &out, std::string &why);

    const uint32_t kFormatVersion = 1;
    const uint64_t kDefaultMaximumDiskBytes = 64ull << 20;     // 64 MB on disk (the install's programs with every variant the game uses take ~ 1 .. 3 MB)
    const size_t kDefaultMaximumMemoryBytes = 16u << 20;       // 16 MB of token streams in memory
    const size_t kMaximumEntryBytes = 1u << 20;                // an entry file larger than this is not read (a vs_2_0 program is a few KB)

    // the default directory: %LOCALAPPDATA%\SwgClientReconstructed\ShaderCache; the environment variable SWG_SHADER_CACHE_DIR names another (tests).  Empty when
    // neither is set.
    std::wstring defaultDirectory();

    struct StoreStatistics
    {
        unsigned memoryHits = 0;
        unsigned diskHits = 0;
        unsigned misses = 0;
        unsigned rejected = 0;           // an entry file that did not verify (it is rebuilt and written again)
        unsigned stored = 0;             // entry files written
        unsigned storeFailures = 0;
        unsigned memoryEvictions = 0;
        unsigned trimmedFiles = 0;       // deleted by the size bound (and stale temporary files)
        double readMs = 0.0;             // reading + verifying entry files
        double writeMs = 0.0;
        std::string lastRejection;
    };

    // The two layers.  Thread safe (one mutex); the plugin uses it from the main thread only.
    class Store
    {
    public:
        Store();
        ~Store();
        Store(const Store &) = delete;
        Store &operator=(const Store &) = delete;

        // directory empty: memory only.  Creates the directory (and its parents).  False when it can not be created (then memory only as well).
        // The entry files there are listed once (the index): a key that is not in the index is a miss without a disk access (entries another client writes
        // later are not seen by this store: their programs are built and written once more).  What this store writes goes into the index.
        bool open(const std::wstring &directory, uint64_t maximumDiskBytes = kDefaultMaximumDiskBytes, size_t maximumMemoryBytes = kDefaultMaximumMemoryBytes);
        // the index's entry files when the store was opened (count, bytes)
        void indexedAtOpen(unsigned &files, uint64_t &bytes) const;
        void close();
        bool hasDisk() const;
        const std::wstring &directory() const { return m_directory; }

        enum Found { kNone = 0, kMemory = 1, kDisk = 2 };
        // the entry of `key` (memory first, then disk; a disk entry goes into memory).  `verifiedGeneration`: what the caller gave markVerified for it last (0: never)
        Found find(const Digest &key, std::shared_ptr<const Entry> &out, uint64_t *verifiedGeneration = nullptr);
        // the memory layer only (kMemory or kNone): for entries that are cheaper to build again than to read from disk
        Found findMemory(const Digest &key, std::shared_ptr<const Entry> &out, uint64_t *verifiedGeneration = nullptr);
        void markVerified(const Digest &key, uint64_t generation);
        // the entry did not verify for the caller (an include file changed): out of memory (the disk file is overwritten by the next put)
        void forget(const Digest &key);
        // into memory, and onto disk (atomically: a temporary file renamed over the entry's name) -- at once, or by the writer thread (setAsynchronousWrites)
        void put(const Digest &key, const Entry &entry);
        // memory only (a duplicate build of this process, or no disk)
        void putMemory(const Digest &key, const Entry &entry);

        // asynchronous: put() queues the file and a writer thread (below normal priority, started when there is work, ended when there is none) writes it, so
        // the caller never waits for the disk.  flush() waits until the queue is written (false: the time ran out).  The destructor flushes.
        void setAsynchronousWrites(bool asynchronous);
        bool flush(unsigned long timeoutMs);
        unsigned pendingWrites() const;

        // the size bound of the directory: when the entry files take more than the maximum, the least recently used go until they take 3/4 of it; temporary
        // files older than an hour (a client that died while writing) go as well.  put() runs it once per Store (the first time it writes).
        void trimDisk();
        // the directory's entry files (count, bytes)
        void diskUsage(unsigned &files, uint64_t &bytes) const;

        StoreStatistics statistics() const;
        std::wstring entryPath(const Digest &key) const;

    private:
        struct MemoryEntry
        {
            std::shared_ptr<const Entry> entry;
            uint64_t verifiedGeneration = 0;
            size_t bytes = 0;
            uint64_t lastUse = 0;
        };
        void putMemoryLocked(const Digest &key, const std::shared_ptr<const Entry> &entry, uint64_t verifiedGeneration);
        bool readDiskLocked(const Digest &key, Entry &out);
        bool writeDiskLocked(const Digest &key, const Entry &entry);
        void trimDiskLocked();
        void queueWriteLocked(const Digest &key, const Entry &entry);
        static unsigned long __stdcall writerMain(void *store);

        static const size_t kMaximumQueuedWrites = 4096;
        mutable std::mutex m_mutex;
        bool m_asynchronous;
        std::deque<std::pair<Digest, Entry>> m_queue;
        bool m_writerRunning;
        bool m_writerBusy;
        void *m_writerModule;                // HMODULE: the writer thread's reference of its module
        void *m_idle;                        // HANDLE: a manual reset event, set while no writer runs
        std::wstring m_directory;
        std::set<Digest> m_onDisk;           // the index (open, then every entry this store wrote)
        unsigned m_filesAtOpen;
        uint64_t m_bytesAtOpen;
        uint64_t m_maximumDiskBytes;
        size_t m_maximumMemoryBytes;
        std::map<Digest, MemoryEntry> m_memory;
        size_t m_memoryBytes;
        uint64_t m_useCounter;
        bool m_trimmed;
        StoreStatistics m_statistics;
    };
}
