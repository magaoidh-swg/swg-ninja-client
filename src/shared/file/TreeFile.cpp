// TreeFile.cpp -- see TreeFile.h for the layout.
#include "TreeFile.h"
#include "Inflate.h"
#include "Md5.h"
#include "TreeFileName.h"

#include <algorithm>
#include <climits>
#include <cstring>
#include <filesystem>

static uint32_t rd32(const unsigned char *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool seekTo(FILE *f, uint64_t off)
{
#ifdef _WIN32
    return _fseeki64(f, (long long)off, SEEK_SET) == 0;
#else
    return fseeko(f, (off_t)off, SEEK_SET) == 0;
#endif
}

static uint64_t fileSize(FILE *f)
{
#ifdef _WIN32
    _fseeki64(f, 0, SEEK_END); return (uint64_t)_ftelli64(f);
#else
    fseeko(f, 0, SEEK_END); return (uint64_t)ftello(f);
#endif
}

static bool fail(std::string *e, const char *m) { if (e) *e = m; return false; }

TreeFileArchive::TreeFileArchive() : fp_(nullptr), version_(0), hasMd5_(false) {}
TreeFileArchive::~TreeFileArchive() { if (fp_) fclose(fp_); }

static bool readBlock(FILE *f, uint64_t off, uint32_t compressor, uint32_t stored, uint32_t raw,
                      std::vector<uint8_t> &out, uint32_t &consumed)
{
    // compressor 0: payload is `raw` bytes (stored size field may be 0 or equal to raw)
    uint32_t n = (compressor == 0) ? raw : stored;
    consumed = n;
    std::vector<uint8_t> buf(n);
    if (!seekTo(f, off) || (n && fread(buf.data(), 1, n, f) != n)) return false;
    if (compressor == 0) { out.swap(buf); return true; }
    if (compressor == 2) return zlibInflate(buf.data(), buf.size(), out, raw) && out.size() == raw;
    return false;
}

bool TreeFileArchive::open(const std::string &path, std::string *error)
{
    path_ = path;
    fp_ = fopen(path.c_str(), "rb");
    if (!fp_) return fail(error, "cannot open file");
    unsigned char h[36];
    if (fread(h, 1, 36, fp_) != 36 || std::memcmp(h, "EERT", 4) != 0) return fail(error, "bad TRE magic");
    // version tag bytes "5000" == little-endian text "0005"
    char vtxt[5] = {(char)h[7], (char)h[6], (char)h[5], (char)h[4], 0};
    version_ = (uint32_t)atoi(vtxt);
    if (version_ != 5) return fail(error, "unsupported TRE version");
    uint32_t num = rd32(h + 8), tocOff = rd32(h + 12), tocComp = rd32(h + 16), tocStored = rd32(h + 20);
    uint32_t nameComp = rd32(h + 24), nameStored = rd32(h + 28), nameRaw = rd32(h + 32);

    std::vector<uint8_t> toc, names;
    uint32_t c1 = 0, c2 = 0;
    if (!readBlock(fp_, tocOff, tocComp, tocStored, num * 24u, toc, c1)) return fail(error, "bad TOC");
    if (!readBlock(fp_, (uint64_t)tocOff + c1, nameComp, nameStored, nameRaw, names, c2)) return fail(error, "bad name block");
    if (toc.size() != (size_t)num * 24) return fail(error, "TOC size mismatch");

    entries_.reserve(num);
    for (uint32_t i = 0; i < num; ++i)
    {
        const unsigned char *r = &toc[(size_t)i * 24];
        TreeFileEntry e;
        e.crc = rd32(r); e.size = rd32(r + 4); e.offset = rd32(r + 8); e.compressor = rd32(r + 12);
        e.storedSize = rd32(r + 16); uint32_t no = rd32(r + 20);
        if (no >= names.size()) return fail(error, "bad name offset");
        e.name = std::string(reinterpret_cast<const char *>(&names[no]));
        e.index = i;
        entries_.push_back(e);
        byName_[e.name] = i;
    }
    uint64_t md5Off = (uint64_t)tocOff + c1 + c2;
    hasMd5_ = fileSize(fp_) >= md5Off + (uint64_t)num * 16;
    if (hasMd5_)
    {
        md5_.resize((size_t)num * 16);
        if (!seekTo(fp_, md5Off) || (num && fread(md5_.data(), 1, md5_.size(), fp_) != md5_.size())) hasMd5_ = false;
    }
    return true;
}

const TreeFileEntry *TreeFileArchive::find(const std::string &n) const
{
    std::map<std::string, uint32_t>::const_iterator it = byName_.find(n);
    return it == byName_.end() ? nullptr : &entries_[it->second];
}

bool TreeFileArchive::readStored(const TreeFileEntry &e, std::vector<uint8_t> &out) const
{
    size_t n = e.compressor ? e.storedSize : e.size;
    out.resize(n);
    if (n == 0) return true;
    std::lock_guard<std::mutex> lock(readMutex_);   // the asynchronous loader's thread reads the archives too
    return seekTo(fp_, e.offset) && fread(out.data(), 1, n, fp_) == n;
}

bool TreeFileArchive::read(const TreeFileEntry &e, std::vector<uint8_t> &out, std::string *error) const
{
    std::vector<uint8_t> raw;
    if (!readStored(e, raw)) return fail(error, "read error");
    if (e.compressor == 0) { out.swap(raw); return true; }
    if (e.compressor != 2) return fail(error, "unknown compressor");
    if (!zlibInflate(raw.data(), raw.size(), out, e.size) || out.size() != e.size) return fail(error, "inflate failed");
    return true;
}

bool TreeFileArchive::verifyMd5(const TreeFileEntry &e) const
{
    if (!hasMd5_) return false;
    std::vector<uint8_t> raw;
    if (!readStored(e, raw)) return false;
    unsigned char d[16]; Md5::digest(raw.data(), raw.size(), d);
    return std::memcmp(d, &md5_[(size_t)e.index * 16], 16) == 0;
}

// ---------------------------------------------------------------------------

// the two file caches (see TreeFile.h).  Keys are normalizePath names (the ASYN data and the cache lists hold fixed-up names already).
struct TreeFile::Caches
{
    std::mutex cachedFilesMutex;                                         // the critical section of the original
    bool haveCachedFiles = false;
    std::map<std::string, std::unique_ptr<CachedFile>> cachedFiles;
    std::mutex searchCacheMutex;                                         // (none in the original, see TreeFile.h)
    std::map<std::string, std::unique_ptr<CachedFile>> searchCache;      // SearchCache +8 (CachedFile: name, data, stored length, compressed, length)
    size_t searchCacheBytes = 0;
};

TreeFile::TreeFile() : caches_(new Caches) {}
TreeFile::~TreeFile() = default;
TreeFile::TreeFile(TreeFile &&) noexcept = default;
TreeFile &TreeFile::operator=(TreeFile &&) noexcept = default;

// the bytes a cached file stands for (ZlibFile / MemoryFile reads of the original)
static bool expandCachedFile(const TreeFile::CachedFile &file, std::vector<uint8_t> &out)
{
    if (!file.compressed)
    {
        out = file.data;
        return true;
    }
    return zlibInflate(file.data.data(), file.data.size(), out, file.length) && out.size() == file.length;
}

bool TreeFile::readCachedFile(const std::string &p, CachedFile &out) const
{
    Resolved r;
    if (!resolve(p, r)) return false;
    if (r.archive)
    {
        if (!r.archive->readStored(*r.entry, out.data)) return false;
        out.length = r.entry->size;
        out.compressed = r.entry->compressor == 2;
        if (r.entry->compressor != 0 && r.entry->compressor != 2) return false;
        return true;
    }
    FILE *fp = fopen(r.looseFile.c_str(), "rb");
    if (!fp) return false;
    uint64_t sz = fileSize(fp); seekTo(fp, 0);
    out.data.resize((size_t)sz);
    bool ok = sz == 0 || fread(out.data.data(), 1, (size_t)sz, fp) == sz;
    fclose(fp);
    out.length = (uint32_t)sz;
    out.compressed = false;
    return ok;
}

void TreeFile::addCachedFile(const std::string &p, std::unique_ptr<CachedFile> file) const
{
    std::lock_guard<std::mutex> lock(caches_->cachedFilesMutex);
    caches_->cachedFiles.insert(std::make_pair(normalizePath(p), std::move(file)));
    caches_->haveCachedFiles = true;
}

void TreeFile::clearCachedFiles() const
{
    std::lock_guard<std::mutex> lock(caches_->cachedFilesMutex);
    caches_->cachedFiles.clear();
    caches_->haveCachedFiles = false;
}

size_t TreeFile::getNumberOfCachedFiles() const
{
    std::lock_guard<std::mutex> lock(caches_->cachedFilesMutex);
    size_t n = 0;
    for (std::map<std::string, std::unique_ptr<CachedFile>>::const_iterator i = caches_->cachedFiles.begin(); i != caches_->cachedFiles.end(); ++i)
        if (i->second) ++n;
    return n;
}

// already cached -> 0; else open the file through the tree and keep its stored bytes
int TreeFile::cacheFile(const std::string &p) const
{
    const std::string n = normalizePath(p);
    {
        std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
        if (caches_->searchCache.find(n) != caches_->searchCache.end())
            return 0;
    }
    std::unique_ptr<CachedFile> file(new CachedFile);
    if (!readCachedFile(p, *file))
        return 0;
    const int storedLength = file->getStoredLength();
    std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
    if (!caches_->searchCache.insert(std::make_pair(n, std::move(file))).second)
        return 0;   // a rejected insertion destroys the new entry
    caches_->searchCacheBytes += (size_t)storedLength;
    return storedLength;
}

size_t TreeFile::getNumberOfSearchCacheFiles() const
{
    std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
    return caches_->searchCache.size();
}

size_t TreeFile::getSearchCacheBytes() const
{
    std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
    return caches_->searchCacheBytes;
}

// The key of every cache and tree lookup: the original's file name fix up (TreeFile::fixUpFileName): leading
// slashes and "./" / "../" prefixes dropped, ASCII lower case, '\' to '/', runs of slashes collapsed (TreeFileName::fixUp).
std::string TreeFile::normalizePath(const std::string &p)
{
    std::vector<char> out(p.size() + 1, '\0');
    TreeFileName::fixUp(out.data(), p.c_str());
    return std::string(out.data());
}

void TreeFile::sortSources()
{
    std::stable_sort(sources_.begin(), sources_.end(), [](const Source &a, const Source &b) {
        if (a.priority != b.priority) return a.priority > b.priority;
        return a.order > b.order;
    });
}

bool TreeFile::addSearchTree(const std::string &trePath, int priority, std::string *error)
{
    std::unique_ptr<TreeFileArchive> a(new TreeFileArchive);
    if (!a->open(trePath, error)) return false;
    Source s; s.priority = priority; s.order = nextOrder_++; s.tre = std::move(a);
    sources_.push_back(std::move(s));
    sortSources();
    mountOrder_.push_back(trePath);
    return true;
}

size_t TreeFile::mountTrees(const std::string &baseDir, std::vector<TreeMount> mounts, std::vector<std::string> *missing)
{
    std::stable_sort(mounts.begin(), mounts.end(), [](const TreeMount &a, const TreeMount &b) {
        if (a.sku != b.sku) return a.sku < b.sku;
        return a.priority < b.priority;
    });
    size_t n = 0;
    for (size_t i = 0; i < mounts.size(); ++i)
    {
        std::string err;
        std::string p = baseDir.empty() ? mounts[i].file : baseDir + "/" + mounts[i].file;
        if (addSearchTree(p, mounts[i].priority, &err)) ++n;
        else if (missing) missing->push_back(mounts[i].file);
    }
    return n;
}

// A loose logical path must stay inside the root: no absolute paths, drive letters or ".." segments.
static bool safeRelative(const std::string &p)
{
    if (p.empty() || p[0] == '/' || p[0] == '\\' || (p.size() > 1 && p[1] == ':')) return false;
    size_t i = 0;
    while (i <= p.size())
    {
        size_t j = p.find_first_of("/\\", i);
        if (j == std::string::npos) j = p.size();
        if (p.compare(i, j - i, "..") == 0) return false;
        i = j + 1;
    }
    return true;
}

void TreeFile::addSearchPath(const std::string &directory, int priority)
{
    Source s; s.priority = priority; s.order = nextOrder_++; s.dir = directory;
    sources_.push_back(std::move(s));
    sortSources();
}

bool TreeFile::resolve(const std::string &logicalPath, Resolved &out) const
{
    std::string n = normalizePath(logicalPath);
    if (!looseRoot_.empty() && safeRelative(logicalPath))
    {
        std::string f = looseRoot_;
        if (f[f.size() - 1] != '/' && f[f.size() - 1] != '\\') f += '/';
        f += logicalPath;
        std::error_code ec;
        if (std::filesystem::is_regular_file(std::filesystem::path(f), ec))
        {
            out.archive = nullptr; out.entry = nullptr; out.priority = INT_MAX; out.looseFile = f;
            return true;
        }
    }
    for (size_t i = 0; i < sources_.size(); ++i)
    {
        const Source &s = sources_[i];
        if (s.tre)
        {
            const TreeFileEntry *e = s.tre->find(n);
            if (e)
            {
                if (e->isTombstone()) return false;   // HYPOTHESIS: deletion marker
                out.archive = s.tre.get(); out.entry = e; out.priority = s.priority; out.looseFile.clear();
                return true;
            }
        }
        else
        {
            std::string f = s.dir;
            if (!f.empty() && f[f.size() - 1] != '/' && f[f.size() - 1] != '\\') f += '/';
            f += logicalPath;
            FILE *fp = fopen(f.c_str(), "rb");
            if (fp) { fclose(fp); out.archive = nullptr; out.entry = nullptr; out.priority = s.priority; out.looseFile = f; return true; }
        }
    }
    return false;
}

bool TreeFile::exists(const std::string &p) const { Resolved r; return resolve(p, r); }

// (1) a file the asynchronous loader handed over is taken (the entry is emptied: it serves one open); (2) the search cache, the node of the
// highest priority (SearchCache::open: a copy of the bytes); (3) the sources
bool TreeFile::open(const std::string &p, std::vector<uint8_t> &out) const
{
    if (caches_)
    {
        std::unique_ptr<CachedFile> taken;
        {
            std::lock_guard<std::mutex> lock(caches_->cachedFilesMutex);
            if (caches_->haveCachedFiles)
            {
                std::map<std::string, std::unique_ptr<CachedFile>>::iterator i = caches_->cachedFiles.find(normalizePath(p));
                if (i != caches_->cachedFiles.end())
                    taken = std::move(i->second);
            }
        }
        if (taken)
            return expandCachedFile(*taken, out);
        std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
        if (!caches_->searchCache.empty())
        {
            std::map<std::string, std::unique_ptr<CachedFile>>::const_iterator i = caches_->searchCache.find(normalizePath(p));
            if (i != caches_->searchCache.end())
                return expandCachedFile(*i->second, out);
        }
    }
    return openSources(p, out);
}

bool TreeFile::openSources(const std::string &p, std::vector<uint8_t> &out) const
{
    Resolved r;
    if (!resolve(p, r)) return false;
    if (r.archive) return r.archive->read(*r.entry, out);
    FILE *fp = fopen(r.looseFile.c_str(), "rb");
    if (!fp) return false;
    uint64_t sz = fileSize(fp); seekTo(fp, 0);
    out.resize((size_t)sz);
    bool ok = sz == 0 || fread(out.data(), 1, (size_t)sz, fp) == sz;
    fclose(fp);
    return ok;
}
