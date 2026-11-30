// TreeFile.cpp -- TreeFile and the SearchNode family.  See TreeFile.h.
#include "TreeFile.h"
#include "FileClasses.h"
#include "ConfigSharedFile.h"
#include "ExitChain.h"
#include "Fatal.h"
#include "Os.h"
#include "CrcStrings.h"
#include "TreeFileName.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

// ---------------------------------------------------------------------------------------------------------------
// file-scope state (the original's)
// ---------------------------------------------------------------------------------------------------------------
namespace
{
    SfMutex                              s_criticalSection;
    std::vector<TreeFile::SearchNode *>  s_searchNodes;
    TreeFile::SearchCache               *s_searchCache;
    std::map<std::string, AbstractFile *> s_cachedFiles;         // keys compared with strcmp order
    bool                                 s_haveCachedFiles;
    bool                                 s_installed;
    int                                  s_numberOfFilesOpenedTotal;
    int                                  s_sizeOfFilesOpenedTotal;

    const char *const kSection = "SharedFile";

    inline char lowerAscii(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }
    inline bool isSlash(char c) { return c == '\\' || c == '/'; }

    // _stricmp in the C locale
    int sfStricmp(const char *a, const char *b)
    {
        for (;; ++a, ++b)
        {
            unsigned char ca = static_cast<unsigned char>(lowerAscii(static_cast<char>(*a)));
            unsigned char cb = static_cast<unsigned char>(lowerAscii(static_cast<char>(*b)));
            if (ca != cb)
                return ca < cb ? -1 : 1;
            if (ca == 0)
                return 0;
        }
    }

    const SharedFileConfig::Source &config()
    {
        static const struct NullSource : SharedFileConfig::Source
        {
            int getKeyInt(const char *, const char *, int, int d) const { return d; }
            bool getKeyBool(const char *, const char *, int, bool d) const { return d; }
            const char *getKeyString(const char *, const char *, int, const char *d) const { return d; }
        } nullSource;
        const SharedFileConfig::Source *source = SharedFileConfig::getSource();
        return source ? *source : nullSource;
    }
}

// ===============================================================================================================
// TreeFile
// ===============================================================================================================

bool TreeFile::isInstalled() { return s_installed; }

// The retail build has no tree file open logging; the shader template list calls this.
bool TreeFile::isLoggingFiles() { return false; }

void TreeFile::install(unsigned int skuBits)
{
    s_installed = true;
    ExitChain::add(&TreeFile::remove, "TreeFile::remove", 0, true);

    const int maxPriority = config().getKeyInt(kSection, "maxSearchPriority", 0, 20);

    bool first = true;
    for (int sku = 0; first || skuBits != 0; first = false, skuBits &= ~(1u << sku), ++sku)
    {
        // sku 0 with no sku bits set means "legacy": no sku infix at all
        char skuText[8] = { 0 };
        if (skuBits != 0)
            std::snprintf(skuText, sizeof(skuText), "_%02d_", sku);

        for (int priority = 0; priority <= maxPriority; ++priority)
        {
            char key[32];
            const char *result;

            std::snprintf(key, sizeof(key), "searchPath%s%d", skuText, priority);
            for (int index = 0; (result = config().getKeyString(kSection, key, index, nullptr)) != nullptr; ++index)
                addSearchPath(result, priority);

            std::snprintf(key, sizeof(key), "searchTree%s%d", skuText, priority);
            for (int index = 0; (result = config().getKeyString(kSection, key, index, nullptr)) != nullptr; ++index)
                addSearchTree(result, priority);

            std::snprintf(key, sizeof(key), "searchTOC%s%d", skuText, priority);
            for (int index = 0; (result = config().getKeyString(kSection, key, index, nullptr)) != nullptr; ++index)
                addSearchTOC(result, priority);
        }

        // preload the configured files into the cached-file table
        const int numberPreloads = ConfigSharedFile::getNumberOfTreeFilePreloads();
        for (int i = 0; i < numberPreloads; ++i)
        {
            const char *path = ConfigSharedFile::getTreeFilePreload(i);
            if (path)
            {
                AbstractFile *file = open(path, AbstractFile::PriorityData, true);
                if (file)
                    addCachedFile(path, file);
            }
        }
    }

    // add an absolute search node and the search cache after all other nodes
    int frontPriority = s_searchNodes.empty() ? 0 : s_searchNodes.front()->getPriority() + 1;
    addSearchAbsolute(config().getKeyInt(kSection, "searchAbsolute", 0, frontPriority));
    frontPriority = s_searchNodes.empty() ? 0 : s_searchNodes.front()->getPriority() + 1;
    addSearchCache(config().getKeyInt(kSection, "searchCache", 0, frontPriority));
}

void TreeFile::remove()
{
    clearCachedFiles();
    s_criticalSection.enter();
    s_installed = false;
    for (size_t i = 0; i < s_searchNodes.size(); ++i)
        delete s_searchNodes[i];
    s_searchNodes.clear();
    s_searchCache = nullptr;
    s_criticalSection.leave();
}

// descending priority
bool TreeFile::searchNodePriorityOrder(const SearchNode *a, const SearchNode *b) { return b->getPriority() < a->getPriority(); }

// binary-search insertion point (the first node whose priority is <= the new one); the new node goes in
// FRONT of equal-priority nodes
void TreeFile::addSearchNode(SearchNode *newNode)
{
    s_criticalSection.enter();
    std::vector<SearchNode *>::iterator point = std::lower_bound(s_searchNodes.begin(), s_searchNodes.end(), newNode, searchNodePriorityOrder);
    s_searchNodes.insert(point, newNode);
    s_criticalSection.leave();
}

void TreeFile::addSearchPath(const char *path, int priority) { addSearchNode(new SearchPath(priority, path)); }

void TreeFile::addSearchAbsolute(int priority) { addSearchNode(new SearchAbsolute(priority)); }

void TreeFile::addSearchCache(int priority)
{
    s_searchCache = new SearchCache(priority);
    addSearchNode(s_searchCache);
}

// a missing archive only produces a warning
void TreeFile::addSearchTree(const char *fileName, int priority)
{
    if (FileStreamer::exists(fileName))
        addSearchNode(new SearchTree(priority, fileName));
    else
        Warning("TreeFile::addSearchTree - [%s] not found\n", fileName);
}

void TreeFile::addSearchTOC(const char *fileName, int priority)
{
    if (FileStreamer::exists(fileName))
        addSearchNode(new SearchTOC(priority, fileName));
    else
        Warning("TreeFile::addSearchTOC - [%s] not found\n", fileName);
}

bool TreeFile::validateSearchTree(const char *fileName) { return SearchTree::validate(fileName); }

void TreeFile::removeAllSearches()
{
    s_criticalSection.enter();
    for (size_t i = 0; i < s_searchNodes.size(); ++i)
        delete s_searchNodes[i];
    s_searchNodes.clear();
    s_criticalSection.leave();
}

// first node (highest priority first) that has the file; stops at a deletion marker
TreeFile::SearchNode *TreeFile::find(const char *fileName)
{
    if (!fileName || *fileName == '\0')
        return nullptr;
    bool deleted = false;
    for (size_t i = 0; i < s_searchNodes.size(); ++i)
    {
        if (s_searchNodes[i]->exists(fileName, deleted))
            return s_searchNodes[i];
        if (deleted)
            break;
    }
    return nullptr;
}

bool TreeFile::exists(const char *fileName)
{
    char fixed[512];
    fixUpFileNameImpl(fixed, fileName);
    return find(fixed) != nullptr;
}

int TreeFile::getFileSize(const char *fileName)
{
    char fixed[512];
    fixUpFileNameImpl(fixed, fileName);
    bool deleted = false;
    for (size_t i = 0; i < s_searchNodes.size(); ++i)
    {
        const int size = s_searchNodes[i]->getFileSize(fixed, deleted);
        if (size >= 0)
            return size;
        if (deleted)
            break;
    }
    return -1;
}

// fixUpFileNameImpl: the state machine of the original; its one implementation is TreeFileName::fixUp
// (asynchronousLoader/TreeFileName.cpp), which the client's file library shares
void TreeFile::fixUpFileNameImpl(char *output, const char *fileName) { TreeFileName::fixUp(output, fileName); }

// the same with the (in, out) argument order
void TreeFile::fixUpFileName(const char *fileName, char *outName) { fixUpFileNameImpl(outName, fileName); }

// the name is NOT fixed up here
bool TreeFile::getPathName(const char *fileName, char *pathName, int pathNameLength)
{
    SearchNode *node = find(fileName);
    if (node)
    {
        node->getPathName(fileName, pathName, pathNameLength);
        return true;
    }
    *pathName = '\0';
    return false;
}

AbstractFile *TreeFile::open(const char *fileName, AbstractFile::PriorityType priority, bool allowFail)
{
    AbstractFile *file = nullptr;
    char fixed[512];
    fixUpFileNameImpl(fixed, fileName);

    s_criticalSection.enter();
    const bool haveCached = s_haveCachedFiles;
    s_criticalSection.leave();
    if (haveCached)
    {
        s_criticalSection.enter();
        std::map<std::string, AbstractFile *>::iterator i = s_cachedFiles.find(fixed);
        if (i != s_cachedFiles.end())
        {
            file = i->second;
            i->second = nullptr;
        }
        s_criticalSection.leave();
        if (file)
            return file;
    }

    bool deleted = false;
    for (size_t i = 0; !file && !deleted && i < s_searchNodes.size(); ++i)
        file = s_searchNodes[i]->open(fixed, priority, deleted);

    if (!file)
    {
        if (!allowFail)
            Fatal("open '%s' not found", fixed);
        return nullptr;
    }
    ++s_numberOfFilesOpenedTotal;
    s_sizeOfFilesOpenedTotal += file->length();
    return file;
}

// the index-th SearchPath node
const char *TreeFile::getSearchPath(int index)
{
    int count = 0;
    for (size_t i = 0; i < s_searchNodes.size(); ++i)
    {
        const SearchPath *searchPath = dynamic_cast<const SearchPath *>(s_searchNodes[i]);
        if (searchPath)
        {
            if (count == index)
                return searchPath->getPathName();
            ++count;
        }
    }
    return nullptr;
}

// shortest trailing path (dropping leading components one at a time) that exists
const char *TreeFile::getShortestExistingPath(const char *path)
{
    if (*path == '\0')
        return nullptr;
    const char *result = nullptr;
    for (;;)
    {
        if (exists(path))
            result = path;
        char c = *path;
        if (c == '\0')
            return result;
        while (!isSlash(c))
        {
            c = *++path;
            if (c == '\0')
                return result;
        }
        if (*path == '\0')
            break;
        ++path;
        if (*path == '\0')
            return result;
    }
    return result;
}

static bool pathcompare(const char *lhs, const char *rhs)
{
    char c = *lhs;
    for (;;)
    {
        if (c == '\0')
            return *rhs == '/';
        if (*rhs == '\0')
            return false;
        char l = lowerAscii(c);
        if (l == '\\')
            l = '/';
        char r = lowerAscii(*rhs);
        if (r == '\\')
            r = '/';
        if (l != r)
            return false;
        c = *++lhs;
        ++rhs;
    }
}

// absolute path of the input, then the first SearchPath node that is a prefix of it
bool TreeFile::stripTreeFileSearchPathFromFile(const char *inputPath, char *outputPath, int outputPathBufferSize)
{
    char absolute[512];
    if (!Os::getAbsolutePath(inputPath, absolute, sizeof(absolute)))
        return false;
    for (size_t i = 0; i < s_searchNodes.size(); ++i)
    {
        const SearchPath *searchPath = dynamic_cast<const SearchPath *>(s_searchNodes[i]);
        if (!searchPath)
            continue;
        const char *path = searchPath->getPathName();
        if (pathcompare(path, absolute))
        {
            const int pathLength = static_cast<int>(std::strlen(path));
            const int outputLength = static_cast<int>(std::strlen(absolute)) - pathLength;
            if (outputLength > outputPathBufferSize)
                return false;
            std::strcpy(outputPath, absolute + pathLength + 1);
            return true;
        }
    }
    return false;
}

bool TreeFile::stripTreeFileSearchPathFromFile(const std::string &inputPath, std::string &outputPath)
{
    char buffer[512];
    if (!stripTreeFileSearchPathFromFile(inputPath.c_str(), buffer, sizeof(buffer)))
        return false;
    outputPath = buffer;
    return true;
}

// first insertion wins; the cache is used by open from now on
void TreeFile::addCachedFile(const char *fileName, AbstractFile *file)
{
    s_criticalSection.enter();
    s_cachedFiles.insert(std::make_pair(std::string(fileName), file));
    s_haveCachedFiles = true;
    s_criticalSection.leave();
}

// delete every file still in the table and empty it
void TreeFile::clearCachedFiles()
{
    s_criticalSection.enter();
    for (std::map<std::string, AbstractFile *>::iterator i = s_cachedFiles.begin(); i != s_cachedFiles.end(); ++i)
        if (i->second)
            delete i->second;
    s_cachedFiles.clear();
    s_haveCachedFiles = false;
    s_criticalSection.leave();
}

int TreeFile::cacheFile(const char *fileName) { return s_searchCache->addCachedFile(fileName); }

int TreeFile::getNumberOfFilesOpenedTotal() { return s_numberOfFilesOpenedTotal; }
int TreeFile::getSizeOfFilesOpenedTotal() { return s_sizeOfFilesOpenedTotal; }
int TreeFile::getNumberOfSearchNodes() { return static_cast<int>(s_searchNodes.size()); }
const TreeFile::SearchNode *TreeFile::getSearchNode(int index) { return s_searchNodes[static_cast<size_t>(index)]; }

AbstractFile *TreeFile::TreeFileFactory::createFile(const char *filename, const char *)
{
    return TreeFile::open(filename, AbstractFile::PriorityData, true);
}

// ===============================================================================================================
// SearchPath
// ===============================================================================================================

// absolute, '/'-separated, lower-case-fixed copy of the configured directory without a trailing '/'
TreeFile::SearchPath::SearchPath(int priority, const char *path) : SearchNode(priority), m_pathName(nullptr), m_pathNameLength(0)
{
    char buffer[512];
    if (!Os::getAbsolutePath(path, buffer, sizeof(buffer)))
        Fatal("Could not convert to absolute path.  Does it exist?  %s", path);
    char *p = buffer + (buffer[0] == '/' ? 1 : 0);
    TreeFile::fixUpFileNameImpl(p, p);
    // note: the length and the stored copy use the whole buffer, the leading '/' (if any) included
    m_pathNameLength = static_cast<int>(std::strlen(buffer));
    if (m_pathNameLength != 0 && buffer[m_pathNameLength - 1] == '/')
    {
        --m_pathNameLength;
        buffer[m_pathNameLength] = '\0';
    }
    m_pathName = sfDuplicateString(buffer);
}

TreeFile::SearchPath::~SearchPath() { sfFree(m_pathName); }

// path + '/' + file name
void TreeFile::SearchPath::makeAbsolutePath(const char *fileName, char *buffer) const
{
    std::strcpy(buffer, m_pathName);
    buffer[m_pathNameLength] = '/';
    std::strcpy(buffer + m_pathNameLength + 1, fileName);
}

bool TreeFile::SearchPath::exists(const char *fileName, bool &) const
{
    char buffer[512];
    makeAbsolutePath(fileName, buffer);
    return FileStreamer::exists(buffer);
}

int TreeFile::SearchPath::getFileSize(const char *fileName, bool &) const
{
    char buffer[512];
    makeAbsolutePath(fileName, buffer);
    return FileStreamer::getFileSize(buffer);
}

void TreeFile::SearchPath::getPathName(const char *fileName, char *pathName, int) const { makeAbsolutePath(fileName, pathName); }

AbstractFile *TreeFile::SearchPath::open(const char *fileName, AbstractFile::PriorityType priority, bool &)
{
    char buffer[512];
    makeAbsolutePath(fileName, buffer);
    FileStreamer::File *file = FileStreamer::open(buffer, false);
    if (!file)
        return nullptr;
    return new FileStreamerFile(priority, *file);
}

// ===============================================================================================================
// SearchAbsolute
// ===============================================================================================================

TreeFile::SearchAbsolute::SearchAbsolute(int priority) : SearchNode(priority) {}
TreeFile::SearchAbsolute::~SearchAbsolute() {}
bool TreeFile::SearchAbsolute::exists(const char *fileName, bool &) const { return FileStreamer::exists(fileName); }
int TreeFile::SearchAbsolute::getFileSize(const char *fileName, bool &) const { return FileStreamer::getFileSize(fileName); }
void TreeFile::SearchAbsolute::getPathName(const char *fileName, char *pathName, int) const { std::strcpy(pathName, fileName); }
AbstractFile *TreeFile::SearchAbsolute::open(const char *fileName, AbstractFile::PriorityType priority, bool &)
{
    FileStreamer::File *file = FileStreamer::open(fileName, false);
    if (!file)
        return nullptr;
    return new FileStreamerFile(priority, *file);
}

// ===============================================================================================================
// SearchTree
// ===============================================================================================================

// header readable, token "TREE", version exactly "0004" (the check is 0x30303033 < v < 0x30303035)
bool TreeFile::SearchTree::validate(const char *fileName)
{
    FileStreamer::File *file = FileStreamer::open(fileName, false);
    if (!file)
        return false;
    Header header;
    const int bytesRead = file->read(0, &header, static_cast<int>(sizeof(header)), AbstractFile::PriorityData);
    delete file;
    return bytesRead == static_cast<int>(sizeof(header)) && header.token == 0x54524545u && header.version > 0x30303033u && header.version < 0x30303035u;
}

// read the 0x24 byte header, then the (optionally zlib) TOC followed by the (optionally zlib) name block
TreeFile::SearchTree::SearchTree(int priority, const char *fileName)
    : SearchNode(priority), m_treeFileName(nullptr), m_treeFile(nullptr), m_version(0), m_numberOfFiles(0), m_fileNames(nullptr), m_tableOfContents(nullptr)
{
    m_treeFileName = sfDuplicateString(fileName);
    m_treeFile = FileStreamer::open(m_treeFileName, true);
    if (!m_treeFile)
        Fatal("failed to open TreeFile %s", m_treeFileName);   // the original dereferences the null pointer
    Header header;
    m_treeFile->read(0, &header, static_cast<int>(sizeof(header)), AbstractFile::PriorityData);
    m_numberOfFiles = static_cast<int>(header.numberOfFiles);
    m_version = header.version;
    if (m_version < 0x30303034u || m_version > 0x30303035u)
    {
        delete m_treeFile;
        m_treeFile = nullptr;
        Fatal("TreeFile corruption detected.  Please do a \"Full Scan\" from the launchpad. (%08x %s)", m_version, m_treeFileName);
        return;
    }

    const int tocSize = m_numberOfFiles * static_cast<int>(sizeof(TableOfContentsEntry));
    m_tableOfContents = static_cast<TableOfContentsEntry *>(sfAlloc(static_cast<size_t>(tocSize)));
    m_fileNames = static_cast<char *>(sfAlloc(header.uncompSizeOfNameBlock));
    std::memset(m_tableOfContents, 0, static_cast<size_t>(tocSize));

    int readPosition = static_cast<int>(header.tocOffset);
    if (header.tocCompressor != 0)
    {
        void *buffer = sfAlloc(header.sizeOfTOC);
        const int bytesRead = m_treeFile->read(readPosition, buffer, static_cast<int>(header.sizeOfTOC), AbstractFile::PriorityData);
        readPosition += bytesRead;
        sfZlibExpand(buffer, static_cast<int>(header.sizeOfTOC), m_tableOfContents, tocSize);
        sfFree(buffer);
    }
    else
        readPosition += m_treeFile->read(readPosition, m_tableOfContents, tocSize, AbstractFile::PriorityData);

    if (header.blockCompressor != 0)
    {
        void *buffer = sfAlloc(header.sizeOfNameBlock);
        m_treeFile->read(readPosition, buffer, static_cast<int>(header.sizeOfNameBlock), AbstractFile::PriorityData);
        sfZlibExpand(buffer, static_cast<int>(header.sizeOfNameBlock), m_fileNames, static_cast<int>(header.uncompSizeOfNameBlock));
        sfFree(buffer);
    }
    else
        m_treeFile->read(readPosition, m_fileNames, static_cast<int>(header.uncompSizeOfNameBlock), AbstractFile::PriorityData);
}

TreeFile::SearchTree::~SearchTree()
{
    sfFree(m_treeFileName);
    sfFree(m_tableOfContents);
    sfFree(m_fileNames);
    delete m_treeFile;
}

// binary search by CRC (of the already normalised name), ties by case-insensitive name; a zero-length entry
// is a deletion marker: *deleted is set and the file counts as absent
bool TreeFile::SearchTree::localExists(const char *fileName, int *index, bool &deleted) const
{
    const unsigned int crc = CrcString::rawCrc(fileName);
    int left = 0, right = m_numberOfFiles - 1, mid = 0;
    bool found = false;
    while (!found && left <= right)
    {
        mid = (left + right) / 2;
        const unsigned int entryCrc = m_tableOfContents[mid].crc;
        if (entryCrc < crc)
            left = mid + 1;
        else if (entryCrc > crc)
            right = mid - 1;
        else
        {
            const int result = sfStricmp(m_fileNames + m_tableOfContents[mid].fileNameOffset, fileName);
            if (result < 0)
                left = mid + 1;
            else if (result > 0)
                right = mid - 1;
            else
                found = true;
        }
    }
    if (!found)
        return false;
    if (m_tableOfContents[mid].length == 0)
    {
        deleted = true;
        return false;
    }
    if (index)
        *index = mid;
    return true;
}

bool TreeFile::SearchTree::exists(const char *fileName, bool &deleted) const { return localExists(fileName, nullptr, deleted); }

int TreeFile::SearchTree::getFileSize(const char *fileName, bool &deleted) const
{
    int index = 0;
    if (!localExists(fileName, &index, deleted))
        return -1;
    return m_tableOfContents[index].length;
}

// "<tree>[<file>]"
void TreeFile::SearchTree::getPathName(const char *fileName, char *pathName, int) const
{
    std::strcpy(pathName, m_treeFileName);
    std::strcat(pathName, "[");
    std::strcat(pathName, fileName);
    std::strcat(pathName, "]");
}

AbstractFile *TreeFile::SearchTree::open(const char *fileName, AbstractFile::PriorityType priority, bool &deleted)
{
    int index = -1;
    if (!localExists(fileName, &index, deleted))
        return nullptr;
    const TableOfContentsEntry &entry = m_tableOfContents[index];
    if (entry.compressor != 0)
    {
        unsigned char *buffer = static_cast<unsigned char *>(sfAlloc(static_cast<size_t>(entry.compressedLength)));
        m_treeFile->read(entry.offset, buffer, entry.compressedLength, priority);
        return new ZlibFile(entry.length, buffer, entry.compressedLength, true);
    }
    return new FileStreamerFile(priority, *m_treeFile, entry.offset, entry.length);
}

// ===============================================================================================================
// SearchTOC
// ===============================================================================================================

// token "TOC ", version "0001"
bool TreeFile::SearchTOC::validate(const char *fileName)
{
    FileStreamer::File *file = FileStreamer::open(fileName, false);
    if (!file)
        return false;
    Header header;
    const int bytesRead = file->read(0, &header, 0x24, AbstractFile::PriorityData);
    delete file;
    return bytesRead == 0x24 && header.token == 0x544f4320u && header.version == 0x30303031u;
}

TreeFile::SearchTOC::SearchTOC(int priority, const char *fileName)
    : SearchNode(priority), m_tocFileName(nullptr), m_tocFile(nullptr), m_treeFiles(nullptr), m_numberOfFiles(0),
      m_treeFileNames(nullptr), m_treeFileNamePointers(nullptr), m_tableOfContents(nullptr), m_fileNames(nullptr)
{
    m_tocFileName = sfDuplicateString(fileName);
    m_tocFile = FileStreamer::open(m_tocFileName, true);
    if (!m_tocFile)
        Fatal("failed to open TOCFile %s", m_tocFileName);
    Header header;
    m_tocFile->read(0, &header, static_cast<int>(sizeof(header)), AbstractFile::PriorityData);
    m_numberOfFiles = static_cast<int>(header.numberOfFiles);

    if (header.version != 0x30303031u)
    {
        delete m_tocFile;
        m_tocFile = nullptr;
        Fatal("Table of Contents File corruption detected.  Please do a \"Full Scan\" from the launchpad. (%08x %s)", header.version, m_tocFileName);
        return;
    }

    m_tableOfContents = static_cast<TableOfContentsEntry *>(sfAlloc(static_cast<size_t>(m_numberOfFiles) * sizeof(TableOfContentsEntry)));
    m_fileNames = static_cast<char *>(sfAlloc(header.uncompSizeOfNameBlock));
    m_treeFileNames = static_cast<char *>(sfAlloc(header.sizeOfTreeFileNameBlock));
    m_treeFiles = static_cast<FileStreamer::File **>(sfAlloc(header.numberOfTreeFiles * sizeof(FileStreamer::File *)));
    m_treeFileNamePointers = static_cast<char **>(sfAlloc(header.numberOfTreeFiles * sizeof(char *)));
    std::memset(m_tableOfContents, 0, static_cast<size_t>(m_numberOfFiles) * sizeof(TableOfContentsEntry));

    // the tree file names come first (right after the 0x24 byte header) and are opened directly
    int readPosition = 0x24;
    readPosition += m_tocFile->read(readPosition, m_treeFileNames, static_cast<int>(header.sizeOfTreeFileNameBlock), AbstractFile::PriorityData);
    int nameOffset = 0;
    for (unsigned int i = 0; i < header.numberOfTreeFiles; ++i)
    {
        m_treeFileNamePointers[i] = m_treeFileNames + nameOffset;
        m_treeFiles[i] = FileStreamer::open(m_treeFileNames + nameOffset, true);
        nameOffset += static_cast<int>(std::strlen(m_treeFileNames + nameOffset)) + 1;
    }

    const int tocSize = m_numberOfFiles * static_cast<int>(sizeof(TableOfContentsEntry));
    if (header.tocCompressor != 0)
    {
        void *buffer = sfAlloc(header.sizeOfTOC);
        readPosition += m_tocFile->read(readPosition, buffer, static_cast<int>(header.sizeOfTOC), AbstractFile::PriorityData);
        sfZlibExpand(buffer, static_cast<int>(header.sizeOfTOC), m_tableOfContents, tocSize);
        sfFree(buffer);
    }
    else
        readPosition += m_tocFile->read(readPosition, m_tableOfContents, tocSize, AbstractFile::PriorityData);

    // the on-disk "file name offset" field holds the name LENGTH: turn it into a running offset into the name block
    unsigned int running = 0;
    for (int i = 0; i < m_numberOfFiles; ++i)
    {
        const unsigned int length = m_tableOfContents[i].fileNameOffset;
        m_tableOfContents[i].fileNameOffset = running;
        running += length + 1;
    }

    if (header.fileNameBlockCompressor != 0)
    {
        // the original allocates only the uncompressed size but reads the compressed size (a stored-only zlib stream would
        // overflow it); the buffer here covers both
        void *buffer = sfAlloc(header.uncompSizeOfNameBlock > header.sizeOfNameBlock ? header.uncompSizeOfNameBlock : header.sizeOfNameBlock);
        m_tocFile->read(readPosition, buffer, static_cast<int>(header.sizeOfNameBlock), AbstractFile::PriorityData);
        sfZlibExpand(buffer, static_cast<int>(header.sizeOfNameBlock), m_fileNames, static_cast<int>(header.uncompSizeOfNameBlock));
        sfFree(buffer);
    }
    else
        m_tocFile->read(readPosition, m_fileNames, static_cast<int>(header.sizeOfNameBlock), AbstractFile::PriorityData);
}

// the original frees the tables and the TOC file but never closes the opened tree files (they live until the
// process exits); they are released here
TreeFile::SearchTOC::~SearchTOC()
{
    sfFree(m_tocFileName);
    sfFree(m_treeFileNames);
    sfFree(m_tableOfContents);
    sfFree(m_fileNames);
    sfFree(m_treeFileNamePointers);
    sfFree(m_treeFiles);
    delete m_tocFile;
}

// same search as SearchTree; found entries with a zero length or a zero offset count as absent
bool TreeFile::SearchTOC::localExists(const char *fileName, int *index) const
{
    const unsigned int crc = CrcString::rawCrc(fileName);
    int left = 0, right = m_numberOfFiles - 1, mid = 0;
    bool found = false;
    while (!found && left <= right)
    {
        mid = (left + right) / 2;
        const unsigned int entryCrc = m_tableOfContents[mid].crc;
        if (entryCrc < crc)
            left = mid + 1;
        else if (entryCrc > crc)
            right = mid - 1;
        else
        {
            const int result = sfStricmp(m_fileNames + m_tableOfContents[mid].fileNameOffset, fileName);
            if (result < 0)
                left = mid + 1;
            else if (result > 0)
                right = mid - 1;
            else
                found = true;
        }
    }
    if (!found)
        return false;
    if (m_tableOfContents[mid].length == 0)
        return false;
    if (m_tableOfContents[mid].offset == 0)
        return false;
    if (index)
        *index = mid;
    return true;
}

bool TreeFile::SearchTOC::exists(const char *fileName, bool &deleted) const
{
    deleted = false;
    return localExists(fileName, nullptr);
}

int TreeFile::SearchTOC::getFileSize(const char *fileName, bool &deleted) const
{
    deleted = false;
    int index = 0;
    if (!localExists(fileName, &index))
        return -1;
    return static_cast<int>(m_tableOfContents[index].length);
}

// "<tree file>[<file>]"; the buffer is left untouched when the file is absent
void TreeFile::SearchTOC::getPathName(const char *fileName, char *pathName, int) const
{
    int index = 0;
    if (!localExists(fileName, &index))
        return;
    std::strcpy(pathName, m_treeFileNamePointers[m_tableOfContents[index].treeFileIndex]);
    std::strcat(pathName, "[");
    std::strcat(pathName, fileName);
    std::strcat(pathName, "]");
}

AbstractFile *TreeFile::SearchTOC::open(const char *fileName, AbstractFile::PriorityType priority, bool &deleted)
{
    deleted = false;
    int index = -1;
    if (!localExists(fileName, &index))
        return nullptr;
    const TableOfContentsEntry &entry = m_tableOfContents[index];
    FileStreamer::File *treeFile = m_treeFiles[entry.treeFileIndex];
    if (entry.compressor == 0)
        return new FileStreamerFile(priority, *treeFile, static_cast<int>(entry.offset), static_cast<int>(entry.length));
    unsigned char *buffer = static_cast<unsigned char *>(sfAlloc(entry.compressedLength));
    treeFile->read(static_cast<int>(entry.offset), buffer, static_cast<int>(entry.compressedLength), priority);
    return new ZlibFile(static_cast<int>(entry.length), buffer, static_cast<int>(entry.compressedLength), true);
}

// ===============================================================================================================
// SearchCache
// ===============================================================================================================

// A preloaded file: the (normalised) name is a PersistentCrcString; the bytes are kept compressed when the source file
// was a ZlibFile.   +0x10 data  +0x14 stored length  +0x18 isCompressed  +0x1c uncompressed length
class TreeFile::SearchCache::CachedFile : public PersistentCrcString
{
public:
    CachedFile(const char *fileName, AbstractFile *file);
    virtual ~CachedFile();
    int getLength() const { return m_isCompressed ? m_uncompressedLength : m_storedLength; }
    int getStoredLength() const { return m_storedLength; }
    AbstractFile *createFile() const;
private:
    unsigned char *m_data;
    int            m_storedLength;
    bool           m_isCompressed;
    int            m_uncompressedLength;
};

TreeFile::SearchCache::CachedFile::CachedFile(const char *fileName, AbstractFile *file)
    : PersistentCrcString(fileName, true), m_data(nullptr), m_storedLength(0), m_isCompressed(false), m_uncompressedLength(0)
{
    m_uncompressedLength = file->length();
    if (file->isZlibCompressed())
    {
        file->getZlibCompressedDataAndClose(m_data, m_storedLength);
        m_isCompressed = true;
    }
    else
    {
        m_data = file->readEntireFileAndClose();
        m_storedLength = m_uncompressedLength;
    }
}

TreeFile::SearchCache::CachedFile::~CachedFile() { sfFree(m_data); m_data = nullptr; }

// a private copy for plain files, a non-owning ZlibFile over the shared compressed bytes otherwise
AbstractFile *TreeFile::SearchCache::CachedFile::createFile() const
{
    if (!m_isCompressed)
    {
        unsigned char *copy = static_cast<unsigned char *>(sfAlloc(static_cast<size_t>(m_storedLength)));
        std::memcpy(copy, m_data, static_cast<size_t>(m_storedLength));
        return new MemoryFile(copy, m_storedLength);
    }
    return new ZlibFile(m_uncompressedLength, m_data, m_storedLength, false);
}

TreeFile::SearchCache::SearchCache(int priority) : SearchNode(priority), m_cachedFileMap(new CachedFileMap) {}

TreeFile::SearchCache::~SearchCache()
{
    for (CachedFileMap::iterator i = m_cachedFileMap->begin(); i != m_cachedFileMap->end(); ++i)
        delete i->second;
    delete m_cachedFileMap;
}

// open the file through the tree, keep its bytes, return its length (0 when already cached)
int TreeFile::SearchCache::addCachedFile(const char *fileName)
{
    bool deleted = false;
    if (exists(fileName, deleted))
        return 0;
    AbstractFile *file = TreeFile::open(fileName, AbstractFile::PriorityData, false);
    CachedFile *cached = new CachedFile(fileName, file);
    const int storedLength = cached->getStoredLength();
    delete file;
    // a rejected insertion (name already present) destroys the new entry, as the original does after the map insert
    if (!m_cachedFileMap->insert(std::make_pair(static_cast<const CrcString *>(cached), cached)).second)
        delete cached;
    return storedLength;
}

bool TreeFile::SearchCache::exists(const char *fileName, bool &deleted) const
{
    deleted = false;
    TemporaryCrcString key(fileName, true);
    return m_cachedFileMap->find(&key) != m_cachedFileMap->end();
}

int TreeFile::SearchCache::getFileSize(const char *fileName, bool &deleted) const
{
    deleted = false;
    TemporaryCrcString key(fileName, true);
    CachedFileMap::const_iterator i = m_cachedFileMap->find(&key);
    if (i == m_cachedFileMap->end())
        return -1;
    return i->second->getLength();
}

// "SearchCache[<file>]"
void TreeFile::SearchCache::getPathName(const char *fileName, char *pathName, int) const
{
    std::strcpy(pathName, "SearchCache[");
    std::strcat(pathName, fileName);
    std::strcat(pathName, "]");
}

AbstractFile *TreeFile::SearchCache::open(const char *fileName, AbstractFile::PriorityType, bool &deleted)
{
    deleted = false;
    TemporaryCrcString key(fileName, true);
    CachedFileMap::const_iterator i = m_cachedFileMap->find(&key);
    if (i == m_cachedFileMap->end())
        return nullptr;
    return i->second->createFile();
}
