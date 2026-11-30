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
// Asynchronous loading and the file caches of the original TreeFile (the implementation of those
// functions is src/shared/sharedFile/TreeFile.cpp):
//   * the asynchronous loader reads ahead on its own thread (readCachedFile).  An archive's FILE * is shared, so every archive read locks the
//     archive (TreeFileArchive::read / readStored).  The original serialises all of its reads through the file streamer thread instead
//     the lock keeps the same "one read of an archive at a time" without that thread.
//   * addCachedFile / clearCachedFiles: TreeFile::addCachedFile / clearCachedFiles -- the files the loader read ahead are handed
//     to the TreeFile for the callback that loads them; open takes such a file first (once: the map entry is emptied).  Locked by one
//     mutex (the original's critical section).
//   * cacheFile: TreeFile::cacheFile -> SearchCache::addCachedFile -- the CachedFileManager's cache list keeps the stored bytes
//     of its files for the rest of the run; the search cache is the node of the highest priority (TreeFile::install adds it last at the
//     front priority + 1), so open() serves those files before any other source.  The original's SearchCache has no lock (CachedFileManager fills it
//     on the main thread while the loader's thread may open files); here a mutex guards it (no behavioural difference, no data race).
#include <cstdint>
#include <cstdio>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct TreeFileEntry
{
    uint32_t crc;
    uint32_t size;        // uncompressed length
    uint32_t offset;
    uint32_t compressor;  // 0 = stored, 2 = zlib
    uint32_t storedSize;  // compressed length (0 when compressor == 0)
    std::string name;     // lower-case, '/' separated
    uint32_t index;       // TOC index (also MD5 block index)
    // zero-length entry at offset 0 = deletion marker that hides lower-priority copies. CONSISTENT with the trace
    // (793 such names; 790 never read, none read from a lower archive) but not directly proven.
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
private:
    std::string path_;
    mutable FILE *fp_;
    uint32_t version_;
    bool hasMd5_;
    std::vector<TreeFileEntry> entries_;
    std::vector<unsigned char> md5_;
    std::map<std::string, uint32_t> byName_;
    mutable std::mutex readMutex_;    // one seek + read of fp_ at a time (the asynchronous loader's thread reads too)
    TreeFileArchive(const TreeFileArchive &);
    TreeFileArchive &operator=(const TreeFileArchive &);
};

// One [SharedFile] searchTree_<sku>_<priority>=<file> entry.
struct TreeMount { std::string file; int sku; int priority; };

// Search-path VFS. Lookup order: (1) the loose root, if set (VERIFIED: original probes <client dir>\<path> first);
// (2) sources by descending priority number (VERIFIED for TRE archives). Equal priority: the source added LATER
// wins (HYPOTHESIS - the trace has no tied duplicate evidence; consistent with ascending mount order).
class TreeFile
{
public:
    // resolve() leaves `out` untouched when it returns false; the defaults keep a never-filled Resolved well defined.
    struct Resolved { const TreeFileArchive *archive = nullptr; const TreeFileEntry *entry = nullptr; int priority = 0; std::string looseFile; };

    // The bytes of one file as the original holds them: a zlib compressed archive entry stays compressed (ZlibFile), any other file is
    // held whole (MemoryFile).  getStoredLength = getZlibCompressedLength / length.
    struct CachedFile
    {
        std::vector<uint8_t> data;   // the stored bytes
        uint32_t length = 0;         // the length of the file (uncompressed)
        bool compressed = false;
        int getStoredLength() const { return static_cast<int>(data.size()); }
    };

    TreeFile();
    ~TreeFile();
    TreeFile(TreeFile &&) noexcept;
    TreeFile &operator=(TreeFile &&) noexcept;

    bool addSearchTree(const std::string &trePath, int priority, std::string *error = nullptr);
    // Loose files are probed first, relative to this directory (the client dir == CWD). Empty = disabled (default).
    void setLooseRoot(const std::string &dir) { looseRoot_ = dir; }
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

    // the file caches of the original TreeFile (see the header comment)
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
private:
    struct Source { int priority; uint32_t order; std::unique_ptr<TreeFileArchive> tre; std::string dir; };
    struct Caches;
    std::vector<Source> sources_;     // kept sorted: highest priority (then latest added) first
    uint32_t nextOrder_ = 0;
    std::string looseRoot_;
    std::vector<std::string> mountOrder_;
    std::unique_ptr<Caches> caches_;
    void sortSources();
    bool openSources(const std::string &logicalPath, std::vector<uint8_t> &out) const;
};

#endif
