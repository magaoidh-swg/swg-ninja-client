// TreeFile.h -- TRE archive reader + priority-ordered search-path VFS.
//
// On-disk layout (little-endian):
//   header (36 bytes): "EERT" | "5000"(version, text "0005" reversed) | numFiles | tocOffset | tocCompressor |
//                      tocSizeStored | nameBlockCompressor | nameBlockSizeStored | nameBlockSizeRaw
//   [file data] ... at tocOffset: TOC (zlib if compressor==2), then name block (zlib if compressor==2),
//   then optional MD5 block: numFiles * 16 bytes (MD5 of each entry's STORED bytes, TOC order).
//   TOC record (24 bytes): nameCrc | size | offset | compressor(0 none, 2 zlib) | storedSize(0 if uncompressed) | nameOffset
#ifndef SWG_FILE_TREEFILE_H
#define SWG_FILE_TREEFILE_H

//
// Asynchronous loading and the file caches of the original TreeFile (the original's own form of those
// functions is src/shared/sharedFile/TreeFile.cpp):
//   * the asynchronous loader reads ahead on its own thread (readCachedFile).  An archive's FILE * is shared, so every archive read locks the
//     archive (TreeFileArchive::read / readStored).  The original serialises all of its reads through the file streamer thread instead;
//     the lock keeps the same "one read of an archive at a time" without that thread.
//   * addCachedFile / clearCachedFiles: TreeFile::addCachedFile / clearCachedFiles -- the files the loader read ahead are handed
//     to the TreeFile for the callback that loads them; open takes such a file first (once: the map entry is emptied).  Locked by one
//     mutex (the original's critical section).
//   * cacheFile: TreeFile::cacheFile -> SearchCache::addCachedFile -- the CachedFileManager's cache list keeps the stored bytes
//     of its files for the rest of the run; the search cache is the node of the highest priority (TreeFile::install adds it last at the
//     front priority + 1), so open() serves those files before any other source.  The original's SearchCache has no lock (CachedFileManager fills it
//     on the main thread while the loader's thread may open files); here a mutex guards it (no behavioural difference, no data race).
//
// Faster loading (an improvement, not part of the original): setParallelLoading turns on the faster loading of
// [ClientImprovements] parallelLoading.  It changes how a file is found and read, never which bytes a lookup or a read returns:
//   * resolve: the loose files come from an index of the client directory (src/shared/file/parallelLoading/LooseFileIndex) instead of a file system probe
//     per lookup, and the archives from one hash index over every mounted archive's names (NameHashTable) instead of a std::map search per archive;
//   * the archives are read through memory-mapped views (MappedFile) instead of fseek + fread under the archive's lock;
//   * worker threads (LoadingWorkerPool) inflate the files the asynchronous loader read (expandAhead) before the main thread's open takes them, and read
//     ahead the files a loading scene names (prefetch); a read-ahead file is used only when the lookup at the time of the open resolves to the very same
//     archive entry (or search cache file) the worker read.
// Without setParallelLoading (the default of the class, and [ClientImprovements] parallelLoading=0 / enabled=0 in the client) every function below
// runs the v1.0 code unchanged.
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct ParallelLoadingOptions;
class MappedFile;

struct TreeFileEntry
{
    uint32_t crc;
    uint32_t size;        // uncompressed length
    uint32_t offset;
    uint32_t compressor;  // 0 = stored, 2 = zlib
    uint32_t storedSize;  // compressed length (0 when compressor == 0)
    std::string name;     // lower-case, '/' separated
    uint32_t index;       // TOC index (also MD5 block index)
    // zero-length entry at offset 0 = deletion marker that hides lower-priority copies.  This is an assumption that fits the
    // behaviour of the original; it is not a documented rule.
    bool isTombstone() const { return size == 0 && offset == 0; }
};

class TreeFileArchive
{
public:
    TreeFileArchive();
    ~TreeFileArchive();
    bool open(const std::string &path, std::string *error = nullptr);
    const std::string &path() const { return path_; }
    uint32_t version() const { return version_; }   // numeric value of the text tag, e.g. 5
    const std::vector<TreeFileEntry> &entries() const { return entries_; }
    const TreeFileEntry *find(const std::string &lowerName) const;
    bool read(const TreeFileEntry &e, std::vector<uint8_t> &out, std::string *error = nullptr) const;
    bool readStored(const TreeFileEntry &e, std::vector<uint8_t> &out) const;
    bool hasMd5Block() const { return hasMd5_; }
    // verify the entry's stored bytes against the MD5 block (false if no block or mismatch)
    bool verifyMd5(const TreeFileEntry &e) const;
    // Faster loading (an improvement): read through memory-mapped views from now on (a read the views cannot serve falls back to fseek + fread); false: the
    // archive could not be mapped and is read as before
    bool enableMappedReads();
    bool isMapped() const { return mapped_ != nullptr; }
private:
    std::string path_;
    mutable FILE *fp_;
    uint32_t version_;
    bool hasMd5_;
    std::vector<TreeFileEntry> entries_;
    std::vector<unsigned char> md5_;
    std::map<std::string, uint32_t> byName_;
    mutable std::mutex readMutex_;    // one seek + read of fp_ at a time (the asynchronous loader's thread reads too)
    std::unique_ptr<MappedFile> mapped_;   // faster loading: the memory-mapped views (null: read with fseek + fread)
    TreeFileArchive(const TreeFileArchive &);
    TreeFileArchive &operator=(const TreeFileArchive &);
};

// One [SharedFile] searchTree_<sku>_<priority>=<file> entry.
struct TreeMount { std::string file; int sku; int priority; };

// Search-path VFS. Lookup order: (1) the loose root, if set (the original probes <client dir>\<path> first);
// (2) sources by descending priority number. Equal priority: the source added LATER
// wins (consistent with ascending mount order).
class TreeFile
{
public:
    // resolve() leaves `out` untouched when it returns false; the defaults keep a never-filled Resolved well defined.
    struct Resolved { const TreeFileArchive *archive = nullptr; const TreeFileEntry *entry = nullptr; int priority = 0; std::string looseFile; };

    // Faster loading: the inflate of a CachedFile's bytes a worker thread runs before the open takes the file (TreeFile.cpp; improved path only)
    struct ExpandJob;

    // The bytes of one file as the original holds them: a zlib compressed archive entry stays compressed (ZlibFile), any other file is
    // held whole (MemoryFile).  getStoredLength = getZlibCompressedLength / length.
    struct CachedFile
    {
        std::vector<uint8_t> data;   // the stored bytes
        uint32_t length = 0;         // the length of the file (uncompressed)
        bool compressed = false;
        int getStoredLength() const { return static_cast<int>(data.size()); }
        // faster loading: set by expandAhead; the destructor cancels a job that has not started and waits for one that runs (it reads `data`)
        std::shared_ptr<ExpandJob> expandJob;

        CachedFile() = default;
        ~CachedFile();
        CachedFile(const CachedFile &) = delete;
        CachedFile &operator=(const CachedFile &) = delete;
    };

    // What the faster loading did (diagnostics, tests)
    struct ParallelLoadingStatistics
    {
        uint64_t looseIndexAnswers = 0;       // loose file lookups the index answered
        uint64_t looseProbes = 0;             // loose file lookups that probed the file system (the index could not decide, or it is unusable)
        uint64_t archiveIndexLookups = 0;
        uint64_t expandAhead = 0;             // inflates handed to the workers
        uint64_t expandReady = 0;             // ... that were done when the open took the file
        uint64_t expandWaited = 0;            // ... that were running (the open waited for them)
        uint64_t expandInline = 0;            // ... that had not started (the open inflated the file itself)
        uint64_t prefetchRequested = 0;       // names queued for reading ahead
        uint64_t prefetchRead = 0;            // ... read by a worker
        uint64_t prefetchHits = 0;            // reads served from a read-ahead file
        uint64_t prefetchWaited = 0;          // ... of which the open waited for the worker
        uint64_t prefetchMisses = 0;          // read-ahead files the open could not use (the lookup resolved elsewhere, or not yet read)
        uint64_t prefetchDropped = 0;         // read-ahead files nobody opened (the session ended, or the budget was full)
        uint64_t prefetchBytesRead = 0;
        uint64_t prefetchBytesUsed = 0;
        uint32_t looseIndexFiles = 0;
        uint32_t looseIndexRebuilds = 0;
        uint32_t archiveIndexNames = 0;
        uint32_t mappedArchives = 0;
        int workerThreads = 0;
    };

    TreeFile();
    ~TreeFile();
    TreeFile(TreeFile &&) noexcept;
    TreeFile &operator=(TreeFile &&) noexcept;

    bool addSearchTree(const std::string &trePath, int priority, std::string *error = nullptr);
    // Loose files are probed first, relative to this directory (the client dir == CWD). Empty = disabled (default).
    void setLooseRoot(const std::string &dir);
    const std::string &looseRoot() const { return looseRoot_; }
    // Eager mount in ascending (sku, priority, given order); archives that cannot be opened are skipped silently and
    // appended to *missing. Returns the number mounted.
    size_t mountTrees(const std::string &baseDir, std::vector<TreeMount> mounts, std::vector<std::string> *missing = nullptr);
    const std::vector<std::string> &mountOrder() const { return mountOrder_; }   // file names in the order opened
    void addSearchPath(const std::string &directory, int priority);
    bool resolve(const std::string &logicalPath, Resolved &out) const;
    bool exists(const std::string &logicalPath) const;
    // the asynchronous loader's cached file (step 1) and then the search cache are tried before the sources
    bool open(const std::string &logicalPath, std::vector<uint8_t> &out) const;
    size_t archiveCount() const { return sources_.size(); }
    static std::string normalizePath(const std::string &p);

    // ---- the file caches of the original TreeFile (see the header comment) ----
    // the stored bytes of a file, from the sources (the read of TreeFile::open(name, PriorityLow, true) on the loader's thread); false when
    // the file does not exist.  Thread safe.
    bool readCachedFile(const std::string &logicalPath, CachedFile &out) const;
    // TreeFile::addCachedFile (the first file added under a name stays) / clearCachedFiles (every file still cached is deleted)
    void addCachedFile(const std::string &logicalPath, std::unique_ptr<CachedFile> file) const;
    void clearCachedFiles() const;
    size_t getNumberOfCachedFiles() const;
    // TreeFile::cacheFile -> SearchCache::addCachedFile: the stored length of the newly cached file, 0 when it was cached already
    // (or does not exist: the original opens it with allowFail false, its only caller tests the existence first)
    int cacheFile(const std::string &logicalPath) const;
    size_t getNumberOfSearchCacheFiles() const;
    size_t getSearchCacheBytes() const;
    // Not in the original (diagnostics and tests): every file of the search cache with its stored bytes, in name order (under the search cache's lock)
    void forEachSearchCacheFile(const std::function<void(const std::string &name, const CachedFile &file)> &visit) const;

    // ---- faster loading, an improvement (see the header comment).  Set up once, after the archives are mounted and before other threads read
    // through this TreeFile (the client: AsynchronousLoaderTreeFile::install, which reads [ClientImprovements]); a disabled `options` changes nothing.  The
    // functions are const like the rest of the interface: they change how files are found and read, not what this TreeFile contains.
    void setParallelLoading(const ParallelLoadingOptions &options) const;
    bool isParallelLoading() const;
    std::string describeParallelLoading() const;
    ParallelLoadingStatistics getParallelLoadingStatistics() const;
    // the asynchronous loader's thread read `file` (readCachedFile): a worker inflates it now, the open that takes it later uses the result
    void expandAhead(CachedFile &file) const;
    // reading ahead: a session spans the loading of a scene; what is read ahead and not opened when it ends is dropped
    enum PrefetchMode
    {
        PM_open,          // for open(): the file's bytes (inflated)
        PM_cachedFile     // for readCachedFile() / cacheFile(): the stored bytes
    };
    void beginPrefetchSession() const;
    void endPrefetchSession() const;
    bool isPrefetchSessionActive() const;
    // queues the names (in this order); with followReferences the IFF files read in PM_open mode are scanned for the names of the files they refer to,
    // which are read ahead too (a few levels deep).  Nothing happens without an active session or without workers.
    void prefetch(const std::vector<std::string> &logicalPaths, PrefetchMode mode, bool followReferences) const;

    // ---- [ClientImprovements] smoothPlay (an improvement): a held read-ahead for play.  A worker reads `logicalPath` ahead (PM_open: the inflated
    // bytes) outside any loading session, and the bytes are held -- through session ends and the read-ahead budget -- until an open of that name takes them
    // (under the same rule as every read-ahead copy: only when the open's own lookup at the time of the open resolves to the very same archive entry) or
    // dropHeldReadAhead forgets them.  A name already queued, read ahead or held is not queued again; a loose file is never read ahead.  Nothing happens
    // without workers (parallelLoading off: the v1.0 TreeFile).  Returns true when the name is queued or held now.
    bool readAheadHeld(const std::string &logicalPath) const;
    void dropHeldReadAhead(const std::string &logicalPath) const;
    size_t getHeldReadAheadBytes() const;   // the bytes the held read-aheads hold now (the ones read; diagnostics)
    // the TreeFile whose setParallelLoading started workers last (the client's one TreeFile; null before, and after it is destroyed): the held read-ahead of
    // code that is not handed the TreeFile (the UI's texture canvases)
    static const TreeFile *getParallelLoadingInstance();
private:
    struct Source { int priority; uint32_t order; std::unique_ptr<TreeFileArchive> tre; std::string dir; };
    struct Caches;
    struct Parallel;     // the faster loading's state
    struct PrefetchJob;  // one read-ahead of the faster loading
    std::vector<Source> sources_;     // kept sorted: highest priority (then latest added) first
    uint32_t nextOrder_ = 0;
    std::string looseRoot_;
    std::vector<std::string> mountOrder_;
    std::unique_ptr<Caches> caches_;  // the file caches (also holds the faster loading's state)
    void sortSources();
    bool openSources(const std::string &logicalPath, std::vector<uint8_t> &out) const;
    // faster loading
    Parallel *parallel() const;
    bool resolveParallel(Parallel &parallel, const std::string &logicalPath, Resolved &out) const;
    bool openParallel(Parallel &parallel, const std::string &logicalPath, std::vector<uint8_t> &out) const;
    bool readResolved(const Resolved &resolved, std::vector<uint8_t> &out) const;
    bool readStoredResolved(const Resolved &resolved, CachedFile &out) const;
    void rebuildArchiveIndex() const;
    void runPrefetchJob(const std::shared_ptr<PrefetchJob> &job) const;
    void queuePrefetch(Parallel &parallel, const std::string &logicalPath, PrefetchMode mode, bool followReferences, int depth) const;
    void discardPrefetched(Parallel &parallel, const std::string &logicalPath) const;
    bool takePrefetched(Parallel &parallel, const std::string &logicalPath, const Resolved *resolved, PrefetchMode mode, bool fromSearchCache,
                        std::vector<uint8_t> *bytes, CachedFile *stored) const;
};

#endif
