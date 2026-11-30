// TreeFile.h -- the client's virtual file system.  A file name is looked up in a list of search nodes ordered by priority: loose
// directories, the absolute path, TRE archives, TOC indexes over several archives and an in-memory cache of preloaded files.
//
// Search node vtables: SearchNode, SearchPath, SearchAbsolute, SearchTree, SearchTOC,
// SearchCache.  Slot order: 0 destructor, 1 debugPrint (an empty `ret` everywhere), 2 exists, 3 getFileSize, 4 getPathName,
// 5 open.  Object layouts: SearchNode {+0 vptr, +4 priority}; SearchPath {+8 path, +0xc path length}; SearchTree {+8 archive name,
// +0xc file, +0x10 version, +0x14 file count, +0x18 name block, +0x1c TOC}; SearchTOC {+8 name, +0xc file, +0x10 archive files,
// +0x14 file count, +0x18 archive name block, +0x1c archive name pointers, +0x20 TOC, +0x24 name block}; SearchCache {+8 map}.
// SearchCache::CachedFile is a PersistentCrcString followed by four words (0x20 bytes): ctor, dtor,
// getLength, getStoredLength, createFile.
#ifndef SWG_SHAREDFILE_TREEFILE_H
#define SWG_SHAREDFILE_TREEFILE_H

#include "AbstractFile.h"
#include "CrcString.h"
#include "FileStreamer.h"
#include "SharedFileSupport.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

class TreeFile
{
public:
    class SearchNode;
    class SearchPath;
    class SearchAbsolute;
    class SearchTree;
    class SearchTOC;
    class SearchCache;

    // the factory AbstractFile users go through (forwards to open)
    class TreeFileFactory : public AbstractFileFactory
    {
    public:
        AbstractFile *createFile(const char *name, const char *mode) override;
    };

    // installation (install, remove = ExitChain "TreeFile::remove")
    static void install(unsigned int skus);
    static void remove();
    static bool isInstalled();
    static bool isLoggingFiles();   // false in the retail build

    // search nodes: path, absolute, cache, tree, TOC; checks an archive header
    static void addSearchPath(const char *directory, int priority);
    static void addSearchAbsolute(int priority);
    static void addSearchCache(int priority);
    static void addSearchTree(const char *archive, int priority);
    static void addSearchTOC(const char *index, int priority);
    static bool validateSearchTree(const char *archive);
    static void removeAllSearches();

    // lookups: exists, size, path name, open
    static bool exists(const char *name);
    static int getFileSize(const char *name);
    static bool getPathName(const char *name, char *result, int resultSize);
    static AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool mayFail);

    // name normalisation: fixUpFileNameImpl takes the destination first, fixUpFileName the source first
    static void fixUpFileNameImpl(char *normalized, const char *name);
    static void fixUpFileName(const char *name, char *normalized);

    // search path helpers
    static const char *getSearchPath(int which);
    static const char *getShortestExistingPath(const char *directory);
    static bool stripTreeFileSearchPathFromFile(const char *fullPath, char *relative, int relativeSize);
    static bool stripTreeFileSearchPathFromFile(const std::string &fullPath, std::string &relative);

    // preloaded files: add, clear, cache one through the search cache
    static void addCachedFile(const char *name, AbstractFile *contents);
    static void clearCachedFiles();
    static int cacheFile(const char *name);

    // diagnostics and tests
    static int getNumberOfFilesOpenedTotal();
    static int getSizeOfFilesOpenedTotal();
    static int getNumberOfSearchNodes();
    static const SearchNode *getSearchNode(int which);
    static SearchNode *find(const char *normalizedName);

private:
    friend class SearchCache;
    static void addSearchNode(SearchNode *node);
    static bool searchNodePriorityOrder(const SearchNode *lhs, const SearchNode *rhs);
};

// ======================================================================
// the abstract node

class TreeFile::SearchNode
{
public:
    explicit SearchNode(int priority) : m_priority(priority) {}
    SearchNode(const SearchNode &) = delete;
    SearchNode &operator=(const SearchNode &) = delete;
    virtual ~SearchNode() = default;

    int getPriority() const { return m_priority; }

    virtual void debugPrint() {}
    // *deleted is set when the node knows the file and knows it to be deleted (stops the search)
    virtual bool exists(const char *name, bool &deleted) const = 0;
    virtual int getFileSize(const char *name, bool &deleted) const = 0;
    virtual void getPathName(const char *name, char *result, int resultSize) const = 0;
    virtual AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool &deleted) = 0;

private:
    int m_priority;
};

// a directory on disk: ctor, dtor, exists, size, path name, open
class TreeFile::SearchPath : public TreeFile::SearchNode
{
public:
    SearchPath(int priority, const char *directory);
    ~SearchPath() override;

    bool exists(const char *name, bool &deleted) const override;
    int getFileSize(const char *name, bool &deleted) const override;
    void getPathName(const char *name, char *result, int resultSize) const override;
    AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool &deleted) override;

    const char *getPathName() const { return m_pathName; }

private:
    void makeAbsolutePath(const char *name, char *joined) const;
    char *m_pathName = nullptr;
    int m_pathNameLength = 0;
};

// names taken as they are: ctor, dtor, exists, size, path name, open
class TreeFile::SearchAbsolute : public TreeFile::SearchNode
{
public:
    explicit SearchAbsolute(int priority);
    ~SearchAbsolute() override;

    bool exists(const char *name, bool &deleted) const override;
    int getFileSize(const char *name, bool &deleted) const override;
    void getPathName(const char *name, char *result, int resultSize) const override;
    AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool &deleted) override;
};

// one TRE archive: validate, ctor, dtor, localExists, exists, size
// path name, open
class TreeFile::SearchTree : public TreeFile::SearchNode
{
public:
    // archive record (0x18 bytes, also the record of version 0004 / 0005 archives on disk)
    struct TableOfContentsEntry
    {
        std::uint32_t crc;
        std::int32_t length;
        std::int32_t offset;
        std::int32_t compressor;
        std::int32_t compressedLength;
        std::int32_t fileNameOffset;
    };

    // archive header (0x24 bytes)
    struct Header
    {
        std::uint32_t token;
        std::uint32_t version;
        std::uint32_t numberOfFiles;
        std::uint32_t tocOffset;
        std::uint32_t tocCompressor;
        std::uint32_t sizeOfTOC;
        std::uint32_t blockCompressor;
        std::uint32_t sizeOfNameBlock;
        std::uint32_t uncompSizeOfNameBlock;
    };

    static bool validate(const char *archive);
    SearchTree(int priority, const char *archive);
    ~SearchTree() override;

    bool exists(const char *name, bool &deleted) const override;
    int getFileSize(const char *name, bool &deleted) const override;
    void getPathName(const char *name, char *result, int resultSize) const override;
    AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool &deleted) override;
    bool localExists(const char *name, int *entry, bool &deleted) const;

    unsigned int getVersion() const { return m_version; }
    int getNumberOfFiles() const { return m_numberOfFiles; }
    const TableOfContentsEntry *getTableOfContents() const { return m_tableOfContents; }
    const char *getFileNames() const { return m_fileNames; }

private:
    char *m_treeFileName = nullptr;
    FileStreamer::File *m_treeFile = nullptr;
    unsigned int m_version = 0;
    int m_numberOfFiles = 0;
    char *m_fileNames = nullptr;
    TableOfContentsEntry *m_tableOfContents = nullptr;
};

// a TOC index over several archives: validate, ctor, dtor, localExists, exists
// size, path name, open
class TreeFile::SearchTOC : public TreeFile::SearchNode
{
public:
    // index record (0x18 bytes); on disk fileNameOffset holds the name length until the constructor turns it into an offset
    struct TableOfContentsEntry
    {
        std::uint8_t compressor;
        std::uint8_t unused;
        std::uint16_t treeFileIndex;
        std::uint32_t crc;
        std::uint32_t fileNameOffset;
        std::uint32_t offset;
        std::uint32_t length;
        std::uint32_t compressedLength;
    };

    // index header (0x24 bytes)
    struct Header
    {
        std::uint32_t token;
        std::uint32_t version;
        std::uint8_t tocCompressor;
        std::uint8_t fileNameBlockCompressor;
        std::uint8_t unusedOne;
        std::uint8_t unusedTwo;
        std::uint32_t numberOfFiles;
        std::uint32_t sizeOfTOC;
        std::uint32_t sizeOfNameBlock;
        std::uint32_t uncompSizeOfNameBlock;
        std::uint32_t numberOfTreeFiles;
        std::uint32_t sizeOfTreeFileNameBlock;
    };

    static bool validate(const char *index);
    SearchTOC(int priority, const char *index);
    ~SearchTOC() override;

    bool exists(const char *name, bool &deleted) const override;
    int getFileSize(const char *name, bool &deleted) const override;
    void getPathName(const char *name, char *result, int resultSize) const override;
    AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool &deleted) override;
    bool localExists(const char *name, int *entry) const;

private:
    char *m_tocFileName = nullptr;
    FileStreamer::File *m_tocFile = nullptr;
    FileStreamer::File **m_treeFiles = nullptr;
    int m_numberOfFiles = 0;
    char *m_treeFileNames = nullptr;
    char **m_treeFileNamePointers = nullptr;
    TableOfContentsEntry *m_tableOfContents = nullptr;
    char *m_fileNames = nullptr;
};

// preloaded files by name CRC: ctor, dtor, addCachedFile, exists, size
// path name, open
class TreeFile::SearchCache : public TreeFile::SearchNode
{
public:
    class CachedFile;

    explicit SearchCache(int priority);
    ~SearchCache() override;

    int addCachedFile(const char *name);

    bool exists(const char *name, bool &deleted) const override;
    int getFileSize(const char *name, bool &deleted) const override;
    void getPathName(const char *name, char *result, int resultSize) const override;
    AbstractFile *open(const char *name, AbstractFile::PriorityType priority, bool &deleted) override;

private:
    struct ByCrcString
    {
        bool operator()(const CrcString *lhs, const CrcString *rhs) const { return *lhs < *rhs; }
    };
    using CachedFileMap = std::map<const CrcString *, CachedFile *, ByCrcString>;
    CachedFileMap *m_cachedFileMap = nullptr;
};

#endif
