// TreeFile.cpp -- see TreeFile.h for the layout.
// The faster loading ("faster loading" below) is an improvement, not part of the original; every v1.0 path
// is kept as it was and runs whenever setParallelLoading was not called with enabled options.
#include "TreeFile.h"
#include "Inflate.h"
#include "Md5.h"
#include "TreeFileName.h"
#include "FrameStutter.h"
#include "AssetReferenceScanner.h"
#include "LoadingWorkerPool.h"
#include "LooseFileIndex.h"
#include "MappedFile.h"
#include "NameHashTable.h"
#include "ParallelLoadingOptions.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <filesystem>
#include <unordered_map>
#include <unordered_set>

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
    _fseeki64(f, 0, SEEK_END);
    return (uint64_t)_ftelli64(f);
#else
    fseeko(f, 0, SEEK_END);
    return (uint64_t)ftello(f);
#endif
}

static bool fail(std::string *error, const char *message)
{
    if (error) *error = message;
    return false;
}
static bool safeRelative(const std::string &p);   // below (the loose root's guard)

TreeFileArchive::TreeFileArchive() : fp_(nullptr), version_(0), hasMd5_(false) {}
TreeFileArchive::~TreeFileArchive() { mapped_.reset(); if (fp_) fclose(fp_); }

// faster loading
bool TreeFileArchive::enableMappedReads()
{
    if (mapped_)
        return true;
    std::unique_ptr<MappedFile> mapped(new MappedFile);
    if (!mapped->open(path_))
        return false;
    mapped_ = std::move(mapped);
    return true;
}

namespace
{
    // faster loading: zlibInflate straight from a mapped view (runs inside MappedFile's in-page-error guard; owns nothing that needs unwinding)
    struct MappedInflate
    {
        std::vector<uint8_t> *out;
        size_t expected;
        bool ok;
    };
    bool inflateMapped(const uint8_t *data, size_t length, void *context)
    {
        MappedInflate &inflate = *static_cast<MappedInflate *>(context);
        inflate.ok = zlibInflate(data, length, *inflate.out, inflate.expected);
        return true;
    }
}

static bool readBlock(FILE *f, uint64_t off, uint32_t compressor, uint32_t stored, uint32_t raw,
                      std::vector<uint8_t> &out, uint32_t &consumed)
{
    // compressor 0: payload is `raw` bytes (stored size field may be 0 or equal to raw)
    uint32_t n = (compressor == 0) ? raw : stored;
    consumed = n;
    std::vector<uint8_t> buf(n);
    if (!seekTo(f, off) || (n && fread(buf.data(), 1, n, f) != n)) return false;
    if (compressor == 0)
    {
        out.swap(buf);
        return true;
    }
    if (compressor == 2) return zlibInflate(buf.data(), buf.size(), out, raw) && out.size() == raw;
    return false;
}

bool TreeFileArchive::open(const std::string &path, std::string *error)
{
    path_ = path;
    fp_ = fopen(path.c_str(), "rb");
    if (!fp_) return fail(error, "cannot open file");
    unsigned char header[36];
    if (fread(header, 1, 36, fp_) != 36 || std::memcmp(header, "EERT", 4) != 0) return fail(error, "bad TRE magic");
    // version tag bytes "5000" == little-endian text "0005"
    char versionText[5] = {(char)header[7], (char)header[6], (char)header[5], (char)header[4], 0};
    version_ = (uint32_t)atoi(versionText);
    if (version_ != 5) return fail(error, "unsupported TRE version");
    uint32_t num = rd32(header + 8), tocOff = rd32(header + 12), tocComp = rd32(header + 16), tocStored = rd32(header + 20);
    uint32_t nameComp = rd32(header + 24), nameStored = rd32(header + 28), nameRaw = rd32(header + 32);

    std::vector<uint8_t> toc, names;
    uint32_t tocConsumed = 0, namesConsumed = 0;
    if (!readBlock(fp_, tocOff, tocComp, tocStored, num * 24u, toc, tocConsumed)) return fail(error, "bad TOC");
    if (!readBlock(fp_, (uint64_t)tocOff + tocConsumed, nameComp, nameStored, nameRaw, names, namesConsumed)) return fail(error, "bad name block");
    if (toc.size() != (size_t)num * 24) return fail(error, "TOC size mismatch");

    entries_.reserve(num);
    for (uint32_t i = 0; i < num; ++i)
    {
        const unsigned char *record = &toc[(size_t)i * 24];
        TreeFileEntry e;
        e.crc = rd32(record);
        e.size = rd32(record + 4);
        e.offset = rd32(record + 8);
        e.compressor = rd32(record + 12);
        e.storedSize = rd32(record + 16);
        uint32_t nameOffset = rd32(record + 20);
        if (nameOffset >= names.size()) return fail(error, "bad name offset");
        e.name = std::string(reinterpret_cast<const char *>(&names[nameOffset]));
        e.index = i;
        entries_.push_back(e);
        byName_[e.name] = i;
    }
    uint64_t md5Off = (uint64_t)tocOff + tocConsumed + namesConsumed;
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
    // faster loading: the mapped views (no lock); a read they cannot serve (out of the file, no view, a read error) is read as before
    if (mapped_ && mapped_->read(e.offset, out.data(), n)) return true;
    std::lock_guard<std::mutex> lock(readMutex_);   // the asynchronous loader's thread reads the archives too
    return seekTo(fp_, e.offset) && fread(out.data(), 1, n, fp_) == n;
}

bool TreeFileArchive::read(const TreeFileEntry &e, std::vector<uint8_t> &out, std::string *error) const
{
    // faster loading: a compressed entry is inflated straight from the mapped view: the same input bytes as the read below, so the same result
    if (mapped_ && e.compressor == 2)
    {
        MappedInflate inflate = { &out, e.size, false };
        if (mapped_->access(e.offset, e.storedSize, &inflateMapped, &inflate))
        {
            if (!inflate.ok || out.size() != e.size) return fail(error, "inflate failed");
            return true;
        }
    }
    std::vector<uint8_t> raw;
    if (!readStored(e, raw)) return fail(error, "read error");
    if (e.compressor == 0)
    {
        out.swap(raw);
        return true;
    }
    if (e.compressor != 2) return fail(error, "unknown compressor");
    if (!zlibInflate(raw.data(), raw.size(), out, e.size) || out.size() != e.size) return fail(error, "inflate failed");
    return true;
}

bool TreeFileArchive::verifyMd5(const TreeFileEntry &e) const
{
    if (!hasMd5_) return false;
    std::vector<uint8_t> raw;
    if (!readStored(e, raw)) return false;
    unsigned char digest[16];
    Md5::digest(raw.data(), raw.size(), digest);
    return std::memcmp(digest, &md5_[(size_t)e.index * 16], 16) == 0;
}

// ---------------------------------------------------------------------------

// The two file caches (see TreeFile.h).  Keys are normalizePath() names (the ASYN data and the cache lists hold fixed-up names already).
struct TreeFile::Caches
{
    std::mutex cachedFilesMutex;                                         // the critical section of the original
    bool haveCachedFiles = false;
    std::map<std::string, std::unique_ptr<CachedFile>> cachedFiles;
    std::mutex searchCacheMutex;                                         // (none in the original, see TreeFile.h)
    std::map<std::string, std::unique_ptr<CachedFile>> searchCache;      // SearchCache +8 (CachedFile: name, data, stored length, compressed, length)
    size_t searchCacheBytes = 0;
    // the faster loading (null on the v1.0 path).  Declared last: destroyed first, so that its worker threads stop while the caches still exist.
    std::unique_ptr<Parallel> parallel;
};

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

// ---- the faster loading's state ----------------------------------------------------------------------------------------------------------------------
namespace
{
    const int kMaximumReferenceDepth = 5;   // object template -> base template -> appearance -> mesh / skeleton -> shader -> texture
}

// the inflate of a CachedFile the asynchronous loader read (expandAhead), on a worker
struct TreeFile::ExpandJob
{
    enum State { queued, running, done, taken };
    std::mutex lock;
    std::condition_variable finished;
    State state = queued;
    const CachedFile *source = nullptr;   // read only while the job runs (~CachedFile waits for a running job)
    std::vector<uint8_t> bytes;
    bool ok = false;
};

TreeFile::CachedFile::~CachedFile()
{
    if (!expandJob)
        return;
    std::unique_lock<std::mutex> lock(expandJob->lock);
    if (expandJob->state == ExpandJob::queued)
        expandJob->state = ExpandJob::taken;      // never runs
    while (expandJob->state == ExpandJob::running)
        expandJob->finished.wait(lock);
}

// one file read ahead
struct TreeFile::PrefetchJob
{
    enum State { queued, running, done, dropped };
    State state = queued;
    std::string key;                       // normalizePath(path)
    std::string path;                      // the name as it was asked for
    PrefetchMode mode = PM_open;
    bool followReferences = false;
    int depth = 0;
    uint32_t session = 0;
    bool ok = false;
    bool fromSearchCache = false;          // PM_open: the search cache's stored bytes, inflated
    Resolved resolved;                     // what the worker's lookup found (only archive entries are read ahead)
    std::vector<uint8_t> bytes;            // PM_open
    std::unique_ptr<CachedFile> stored;    // PM_cachedFile
    size_t heldBytes = 0;
    bool held = false;                     // readAheadHeld -- belongs to no session, not dropped by a session end or the budget
};

struct TreeFile::Parallel
{
    explicit Parallel(const ParallelLoadingOptions &o) : options(o) {}
    ParallelLoadingOptions options;
    const TreeFile *owner = nullptr;       // the TreeFile this belongs to (kept current by the move operations)
    LooseFileIndex loose;
    bool looseUsable = false;
    NameHashTable names;
    bool namesReady = false;
    uint32_t mappedArchives = 0;

    std::atomic<uint64_t> looseIndexAnswers{ 0 }, looseProbes{ 0 }, archiveIndexLookups{ 0 };
    std::atomic<uint64_t> expandAhead{ 0 }, expandReady{ 0 }, expandWaited{ 0 }, expandInline{ 0 };
    std::atomic<uint64_t> prefetchRequested{ 0 }, prefetchRead{ 0 }, prefetchHits{ 0 }, prefetchWaited{ 0 }, prefetchMisses{ 0 }, prefetchDropped{ 0 };
    std::atomic<uint64_t> prefetchBytesRead{ 0 }, prefetchBytesUsed{ 0 };

    // the read-ahead.  Lock order: a Caches lock may be held when this one is taken, never the other way round; a worker holds none of them while it reads.
    std::mutex prefetchLock;
    std::condition_variable prefetchChanged;
    uint32_t session = 0;
    bool sessionActive = false;
    std::unordered_map<std::string, std::shared_ptr<PrefetchJob>> openJobs;
    std::unordered_map<std::string, std::shared_ptr<PrefetchJob>> storedJobs;
    std::unordered_set<std::string> requested;           // the PM_open names of this session (each name, and its references, once)
    std::deque<std::weak_ptr<PrefetchJob>> doneOrder;    // finished jobs, oldest first: the unused ones are dropped first when the budget is full

    // under prefetchLock: forget a job's bytes
    void release(PrefetchJob &job)
    {
        if (job.heldBytes && pool && !job.held)          // a held read-ahead's bytes are outside the loading read-ahead's budget
            pool->addHeldBytes(-static_cast<int64_t>(job.heldBytes));
        job.heldBytes = 0;
        std::vector<uint8_t>().swap(job.bytes);
        job.stored.reset();
        job.state = PrefetchJob::dropped;
    }
    std::unordered_map<std::string, std::shared_ptr<PrefetchJob>> &jobsFor(PrefetchMode mode) { return mode == PM_open ? openJobs : storedJobs; }

    // last: destroyed first (its threads stop before anything they use goes away)
    std::unique_ptr<LoadingWorkerPool> pool;
};

namespace
{
    // the TreeFile whose setParallelLoading started workers last (getParallelLoadingInstance); kept current by the destructor and the move operations
    std::atomic<const TreeFile *> s_parallelLoadingInstance{ nullptr };

    void replaceParallelLoadingInstance(const TreeFile *from, const TreeFile *to)
    {
        const TreeFile *expected = from;
        s_parallelLoadingInstance.compare_exchange_strong(expected, to);
    }
}

const TreeFile *TreeFile::getParallelLoadingInstance() { return s_parallelLoadingInstance.load(); }

TreeFile::TreeFile() : caches_(new Caches) {}
TreeFile::~TreeFile()
{
    replaceParallelLoadingInstance(this, nullptr);
}
TreeFile::TreeFile(TreeFile &&other) noexcept
: sources_(std::move(other.sources_)), nextOrder_(other.nextOrder_), looseRoot_(std::move(other.looseRoot_)), mountOrder_(std::move(other.mountOrder_)),
  caches_(std::move(other.caches_))
{
    if (caches_ && caches_->parallel)
        caches_->parallel->owner = this;
    replaceParallelLoadingInstance(&other, this);
}
TreeFile &TreeFile::operator=(TreeFile &&other) noexcept
{
    if (this != &other)
    {
        replaceParallelLoadingInstance(this, nullptr);   // this TreeFile's workers stop now
        caches_.reset();   // the workers of this TreeFile stop before its archives go away
        sources_ = std::move(other.sources_);
        nextOrder_ = other.nextOrder_;
        looseRoot_ = std::move(other.looseRoot_);
        mountOrder_ = std::move(other.mountOrder_);
        caches_ = std::move(other.caches_);
        if (caches_ && caches_->parallel)
            caches_->parallel->owner = this;
        replaceParallelLoadingInstance(&other, this);
    }
    return *this;
}

TreeFile::Parallel *TreeFile::parallel() const { return caches_ ? caches_->parallel.get() : nullptr; }

void TreeFile::setLooseRoot(const std::string &dir)
{
    looseRoot_ = dir;
    if (Parallel *const p = parallel())
        p->looseUsable = p->options.looseIndex && !dir.empty() && p->loose.open(dir);
}

void TreeFile::setParallelLoading(const ParallelLoadingOptions &options) const
{
    if (!options.enabled || !caches_ || caches_->parallel)
        return;
    std::unique_ptr<Parallel> p(new Parallel(options));
    p->owner = this;
    if (options.looseIndex && !looseRoot_.empty())
        p->looseUsable = p->loose.open(looseRoot_);
    if (options.mappedArchives)
    {
        MappedFile::setViewBudget(static_cast<size_t>(options.viewMegabytes) << 20);
        for (size_t i = 0; i < sources_.size(); ++i)
            if (sources_[i].tre && sources_[i].tre->enableMappedReads())
                ++p->mappedArchives;
    }
    caches_->parallel = std::move(p);
    if (options.archiveIndex)
        rebuildArchiveIndex();
    if (options.workers)
    {
        caches_->parallel->pool.reset(new LoadingWorkerPool(options.getWorkerThreadCount(), static_cast<int64_t>(options.prefetchMegabytes) << 20));
        s_parallelLoadingInstance.store(this);   // for getParallelLoadingInstance
    }
}

bool TreeFile::isParallelLoading() const { return parallel() != nullptr; }

void TreeFile::rebuildArchiveIndex() const
{
    Parallel *const p = parallel();
    if (!p || !p->options.archiveIndex)
        return;
    p->namesReady = false;
    p->names.clear();
    size_t total = 0;
    for (size_t i = 0; i < sources_.size(); ++i)
        if (sources_[i].tre)
            total += sources_[i].tre->entries().size();
    p->names.reserve(total);
    for (size_t i = 0; i < sources_.size(); ++i)
    {
        if (!sources_[i].tre)
            continue;
        const std::vector<TreeFileEntry> &entries = sources_[i].tre->entries();
        for (size_t j = 0; j < entries.size(); ++j)
            p->names.insert(entries[j].name.data(), entries[j].name.size(), static_cast<uint32_t>(i), &entries[j]);
    }
    p->namesReady = true;
}

std::string TreeFile::describeParallelLoading() const
{
    const Parallel *const p = parallel();
    if (!p)
        return "off (the v1.0 file system)";
    char text[512];
    std::snprintf(text, sizeof(text), "%s; loose file index %s (%u files, %u directories left to the probe), archive index %u names of %u archives (%u KB), %u archives mapped",
                  p->options.describe().c_str(), p->looseUsable ? "in use" : "not in use (every lookup probes)", static_cast<unsigned>(p->loose.getNumberOfFiles()),
                  static_cast<unsigned>(p->loose.getNumberOfUncertainDirectories()),
                  static_cast<unsigned>(p->names.size()), static_cast<unsigned>(archiveCount()), static_cast<unsigned>(p->names.getMemoryBytes() >> 10),
                  p->mappedArchives);
    return text;
}

TreeFile::ParallelLoadingStatistics TreeFile::getParallelLoadingStatistics() const
{
    ParallelLoadingStatistics s;
    const Parallel *const p = parallel();
    if (!p)
        return s;
    s.looseIndexAnswers = p->looseIndexAnswers.load();
    s.looseProbes = p->looseProbes.load();
    s.archiveIndexLookups = p->archiveIndexLookups.load();
    s.expandAhead = p->expandAhead.load();
    s.expandReady = p->expandReady.load();
    s.expandWaited = p->expandWaited.load();
    s.expandInline = p->expandInline.load();
    s.prefetchRequested = p->prefetchRequested.load();
    s.prefetchRead = p->prefetchRead.load();
    s.prefetchHits = p->prefetchHits.load();
    s.prefetchWaited = p->prefetchWaited.load();
    s.prefetchMisses = p->prefetchMisses.load();
    s.prefetchDropped = p->prefetchDropped.load();
    s.prefetchBytesRead = p->prefetchBytesRead.load();
    s.prefetchBytesUsed = p->prefetchBytesUsed.load();
    s.looseIndexFiles = static_cast<uint32_t>(p->loose.getNumberOfFiles());
    s.looseIndexRebuilds = p->loose.getNumberOfRebuilds();
    s.archiveIndexNames = static_cast<uint32_t>(p->names.size());
    s.mappedArchives = p->mappedArchives;
    s.workerThreads = p->pool ? p->pool->getNumberOfThreads() : 0;
    return s;
}

// the archive part of readCachedFile (v1.0 code, shared by the workers)
bool TreeFile::readStoredResolved(const Resolved &r, CachedFile &out) const
{
    if (!r.archive->readStored(*r.entry, out.data)) return false;
    out.length = r.entry->size;
    out.compressed = r.entry->compressor == 2;
    if (r.entry->compressor != 0 && r.entry->compressor != 2) return false;
    return true;
}

bool TreeFile::readResolved(const Resolved &r, std::vector<uint8_t> &out) const { return r.archive->read(*r.entry, out); }

void TreeFile::expandAhead(CachedFile &file) const
{
    Parallel *const p = parallel();
    if (!p || !p->pool || !file.compressed || file.expandJob)
        return;
    std::shared_ptr<ExpandJob> job(new ExpandJob);
    job->source = &file;
    file.expandJob = job;
    ++p->expandAhead;
    // (the files a loader file names are NOT read ahead from here: the loader's own record lists hand most of them over, so reading them ahead as well
    // reads far more than is used and does not shorten the loading)
    p->pool->submitUrgent([job]() {
        {
            std::lock_guard<std::mutex> lock(job->lock);
            if (job->state != ExpandJob::queued)
                return;
            job->state = ExpandJob::running;
        }
        std::vector<uint8_t> bytes;
        const bool ok = expandCachedFile(*job->source, bytes);
        {
            std::lock_guard<std::mutex> lock(job->lock);
            job->bytes.swap(bytes);
            job->ok = ok;
            job->state = ExpandJob::done;
        }
        job->finished.notify_all();
    });
}

void TreeFile::beginPrefetchSession() const
{
    Parallel *const p = parallel();
    if (!p || !p->pool || !p->options.readAhead)
        return;
    endPrefetchSession();
    std::lock_guard<std::mutex> lock(p->prefetchLock);
    p->sessionActive = true;
}

void TreeFile::endPrefetchSession() const
{
    Parallel *const p = parallel();
    if (!p || !p->pool)
        return;
    bool heldQueued = false;
    {
        std::lock_guard<std::mutex> lock(p->prefetchLock);
        p->sessionActive = false;
        ++p->session;
        for (int m = 0; m < 2; ++m)
        {
            std::unordered_map<std::string, std::shared_ptr<PrefetchJob>> &jobs = m == 0 ? p->openJobs : p->storedJobs;
            for (std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::iterator i = jobs.begin(); i != jobs.end();)
            {
                PrefetchJob &job = *i->second;
                if (job.held)
                {
                    // a held read-ahead belongs to no session (readAheadHeld); one still waiting for a worker is queued again below
                    heldQueued = heldQueued || job.state == PrefetchJob::queued;
                    ++i;
                    continue;
                }
                if (job.state == PrefetchJob::done && job.ok)
                    ++p->prefetchDropped;
                if (job.state != PrefetchJob::running)      // a running job drops its own bytes when it sees the session ended
                    p->release(job);
                i = jobs.erase(i);
            }
        }
        p->requested.clear();
        p->doneOrder.clear();
    }
    p->pool->clearBackground();
    if (heldQueued)
    {
        // clearBackground took the held jobs that had not started out of the workers' queue: they go back in (a job a worker took meanwhile runs once:
        // runPrefetchJob starts only a queued one)
        std::vector<std::shared_ptr<PrefetchJob>> again;
        {
            std::lock_guard<std::mutex> lock(p->prefetchLock);
            for (std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::iterator i = p->openJobs.begin(); i != p->openJobs.end(); ++i)
                if (i->second->held && i->second->state == PrefetchJob::queued)
                    again.push_back(i->second);
        }
        Parallel *const parallelState = p;
        for (size_t i = 0; i < again.size(); ++i)
        {
            const std::shared_ptr<PrefetchJob> job = again[i];
            p->pool->submitBackground([parallelState, job]() { parallelState->owner->runPrefetchJob(job); }, false);
        }
    }
    p->prefetchChanged.notify_all();
}

bool TreeFile::isPrefetchSessionActive() const
{
    Parallel *const p = parallel();
    if (!p || !p->pool)
        return false;
    std::lock_guard<std::mutex> lock(p->prefetchLock);
    return p->sessionActive;
}

void TreeFile::prefetch(const std::vector<std::string> &logicalPaths, PrefetchMode mode, bool followReferences) const
{
    Parallel *const p = parallel();
    if (!p || !p->pool)
        return;
    for (size_t i = 0; i < logicalPaths.size(); ++i)
        queuePrefetch(*p, logicalPaths[i], mode, followReferences, 0);
}

bool TreeFile::readAheadHeld(const std::string &logicalPath) const
{
    Parallel *const p = parallel();
    if (!p || !p->pool || !p->options.readAhead)
        return false;
    const std::string key = normalizePath(logicalPath);
    if (key.empty())
        return false;
    // only names an archive has (a loose file is read by the open itself)
    if (p->namesReady)
    {
        const NameHashTable::Entry *const entry = p->names.find(key.data(), key.size());
        if (!entry || static_cast<const TreeFileEntry *>(entry->payload)->isTombstone())
            return false;
    }
    std::shared_ptr<PrefetchJob> job;
    {
        std::lock_guard<std::mutex> lock(p->prefetchLock);
        const std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::const_iterator i = p->openJobs.find(key);
        if (i != p->openJobs.end())
        {
            if (i->second->held)
                return true;                                   // queued, read or held already
            if (i->second->state == PrefetchJob::queued || i->second->state == PrefetchJob::running || (i->second->state == PrefetchJob::done && i->second->ok))
                return false;                                  // a loading session's read-ahead of the name serves it (and goes with its session)
        }
        job.reset(new PrefetchJob);
        job->key = key;
        job->path = logicalPath;
        job->mode = PM_open;
        job->followReferences = false;
        job->depth = 0;
        job->session = p->session;
        job->held = true;
        p->openJobs[key] = job;
        ++p->prefetchRequested;
    }
    Parallel *const parallelState = p;
    p->pool->submitBackground([parallelState, job]() { parallelState->owner->runPrefetchJob(job); }, false);
    return true;
}

void TreeFile::dropHeldReadAhead(const std::string &logicalPath) const
{
    Parallel *const p = parallel();
    if (!p || !p->pool)
        return;
    const std::string key = normalizePath(logicalPath);
    std::lock_guard<std::mutex> lock(p->prefetchLock);
    std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::iterator i = p->openJobs.find(key);
    if (i == p->openJobs.end() || !i->second->held)
        return;
    if (i->second->state != PrefetchJob::running)       // a running one sees that it left the map and drops its bytes itself
    {
        if (i->second->state == PrefetchJob::done && i->second->ok)
            ++p->prefetchDropped;
        p->release(*i->second);
    }
    p->openJobs.erase(i);
}

size_t TreeFile::getHeldReadAheadBytes() const
{
    Parallel *const p = parallel();
    if (!p || !p->pool)
        return 0;
    size_t bytes = 0;
    std::lock_guard<std::mutex> lock(p->prefetchLock);
    for (std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::const_iterator i = p->openJobs.begin(); i != p->openJobs.end(); ++i)
        if (i->second->held)
            bytes += i->second->heldBytes;
    return bytes;
}

void TreeFile::queuePrefetch(Parallel &p, const std::string &logicalPath, PrefetchMode mode, bool followReferences, int depth) const
{
    const std::string key = normalizePath(logicalPath);
    if (key.empty())
        return;
    // only names an archive has are read ahead (a loose file is read by the open itself)
    if (p.namesReady)
    {
        const NameHashTable::Entry *const entry = p.names.find(key.data(), key.size());
        if (!entry || static_cast<const TreeFileEntry *>(entry->payload)->isTombstone())
            return;
    }
    std::shared_ptr<PrefetchJob> job;
    {
        std::lock_guard<std::mutex> lock(p.prefetchLock);
        if (!p.sessionActive)
            return;
        std::unordered_map<std::string, std::shared_ptr<PrefetchJob>> &jobs = p.jobsFor(mode);
        if (mode == PM_open)
        {
            // a held read-ahead of the name (readAheadHeld) serves the open; it stays in the map
            const std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::const_iterator h = jobs.find(key);
            if (h != jobs.end() && h->second->held)
                return;
        }
        if (mode == PM_open ? !p.requested.insert(key).second : jobs.count(key) != 0)
            return;
        job.reset(new PrefetchJob);
        job->key = key;
        job->path = logicalPath;
        job->mode = mode;
        job->followReferences = followReferences;
        job->depth = depth;
        job->session = p.session;
        jobs[key] = job;
        ++p.prefetchRequested;
    }
    Parallel *const parallelState = &p;
    p.pool->submitBackground([parallelState, job]() { parallelState->owner->runPrefetchJob(job); }, depth > 0);
}

void TreeFile::runPrefetchJob(const std::shared_ptr<PrefetchJob> &job) const
{
    Parallel &p = *parallel();
    {
        std::lock_guard<std::mutex> lock(p.prefetchLock);
        if (job->state != PrefetchJob::queued || (!job->held && job->session != p.session))   // a held job belongs to no session
            return;
        job->state = PrefetchJob::running;
    }
    bool ok = false;
    size_t held = 0;
    std::vector<std::string> references;
    if (job->mode == PM_open)
    {
        // a file of the search cache is the search cache's stored bytes, inflated (open serves the search cache before the sources)
        const CachedFile *cached = nullptr;
        {
            std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
            std::map<std::string, std::unique_ptr<CachedFile>>::const_iterator i = caches_->searchCache.find(job->key);
            if (i != caches_->searchCache.end())
                cached = i->second.get();   // never removed while the TreeFile exists
        }
        if (cached)
        {
            job->fromSearchCache = true;
            ok = expandCachedFile(*cached, job->bytes);
        }
        else if (resolve(job->path, job->resolved) && job->resolved.archive)
            ok = readResolved(job->resolved, job->bytes);
        held = ok ? job->bytes.size() : 0;
        if (ok && job->followReferences && job->depth < kMaximumReferenceDepth && AssetReferenceScanner::isIff(job->bytes.data(), job->bytes.size()))
            AssetReferenceScanner::scan(job->bytes.data(), job->bytes.size(), references);
    }
    else
    {
        job->stored.reset(new CachedFile);
        if (resolve(job->path, job->resolved) && job->resolved.archive)
            ok = readStoredResolved(job->resolved, *job->stored);
        held = ok ? job->stored->data.size() : 0;
    }
    bool sessionActive = false;
    {
        std::lock_guard<std::mutex> lock(p.prefetchLock);
        sessionActive = p.sessionActive && job->session == p.session;
        if (job->held)
        {
            // readAheadHeld: kept until an open takes it or dropHeldReadAhead forgets it; outside the budget of the loading read-ahead (its bytes are not
            // counted in the pool's held bytes, so they never hold back a loading session's reads) and its eviction order (doneOrder); no references followed.
            // A job dropped while it was read (dropHeldReadAhead) is not in openJobs any more: its bytes go.
            std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::iterator i = p.openJobs.find(job->key);
            if (!ok || i == p.openJobs.end() || i->second != job)
            {
                p.release(*job);
                job->ok = false;
                job->state = PrefetchJob::done;
                if (i != p.openJobs.end() && i->second == job)
                    p.openJobs.erase(i);     // nothing to hold: the open reads the file itself
            }
            else
            {
                job->ok = true;
                job->state = PrefetchJob::done;
                job->heldBytes = held;
                ++p.prefetchRead;
                p.prefetchBytesRead += held;
            }
            references.clear();
            sessionActive = false;
        }
        else if (!sessionActive)
        {
            p.release(*job);    // the session ended while the file was read
        }
        else if (!ok)
        {
            p.release(*job);                 // nothing to hold: the open reads the file itself
            job->ok = false;
            job->state = PrefetchJob::done;
        }
        else
        {
            // the budget is full: drop the oldest files nobody has opened yet (the read-ahead goes on with the newer names)
            while (p.pool->getHeldBytes() + static_cast<int64_t>(held) > p.pool->getBudgetBytes() && !p.doneOrder.empty())
            {
                const std::shared_ptr<PrefetchJob> oldest = p.doneOrder.front().lock();
                p.doneOrder.pop_front();
                if (!oldest || oldest->state != PrefetchJob::done)
                    continue;
                std::unordered_map<std::string, std::shared_ptr<PrefetchJob>> &jobs = p.jobsFor(oldest->mode);
                std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::iterator i = jobs.find(oldest->key);
                if (i != jobs.end() && i->second == oldest)
                    jobs.erase(i);
                p.release(*oldest);
                ++p.prefetchDropped;
            }
            job->ok = true;
            job->state = PrefetchJob::done;
            job->heldBytes = held;
            p.pool->addHeldBytes(static_cast<int64_t>(held));
            ++p.prefetchRead;
            p.prefetchBytesRead += held;
            p.doneOrder.push_back(job);
        }
    }
    p.prefetchChanged.notify_all();
    // queued in front of the rest, last first: they are read next, in the order the file names them
    if (sessionActive)
        for (size_t i = references.size(); i-- > 0;)
            queuePrefetch(p, references[i], PM_open, true, job->depth + 1);
}

bool TreeFile::takePrefetched(Parallel &p, const std::string &logicalPath, const Resolved *resolved, PrefetchMode mode, bool fromSearchCache,
                              std::vector<uint8_t> *bytes, CachedFile *stored) const
{
    if (!p.pool)
        return false;
    const std::string key = normalizePath(logicalPath);
    std::unique_lock<std::mutex> lock(p.prefetchLock);
    std::unordered_map<std::string, std::shared_ptr<PrefetchJob>> &jobs = p.jobsFor(mode);
    std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::iterator i = jobs.find(key);
    if (i == jobs.end())
        return false;
    const std::shared_ptr<PrefetchJob> job = i->second;
    if (job->state == PrefetchJob::queued)
    {
        // not started: the caller reads the file now and the worker skips it
        jobs.erase(i);
        p.release(*job);
        ++p.prefetchMisses;
        return false;
    }
    bool waited = false;
    while (job->state == PrefetchJob::running)
    {
        waited = true;
        p.prefetchChanged.wait(lock);
    }
    i = jobs.find(key);
    if (i != jobs.end() && i->second == job)
        jobs.erase(i);
    if (job->state != PrefetchJob::done)
        return false;   // dropped while it was read (the session ended, or the budget took it)
    // the read-ahead bytes are the bytes of the open only when they come from the very same place the open's own lookup found now
    bool usable = job->ok && job->fromSearchCache == fromSearchCache;
    if (usable && !fromSearchCache)
        usable = resolved && resolved->archive && resolved->archive == job->resolved.archive && resolved->entry == job->resolved.entry;
    if (!usable)
    {
        p.release(*job);
        ++p.prefetchMisses;
        return false;
    }
    p.prefetchBytesUsed += job->heldBytes;
    if (mode == PM_open)
        bytes->swap(job->bytes);
    else
    {
        stored->data.swap(job->stored->data);
        stored->length = job->stored->length;
        stored->compressed = job->stored->compressed;
    }
    p.release(*job);
    ++p.prefetchHits;
    if (waited)
        ++p.prefetchWaited;
    return true;
}

void TreeFile::discardPrefetched(Parallel &p, const std::string &logicalPath) const
{
    if (!p.pool)
        return;
    const std::string key = normalizePath(logicalPath);
    std::lock_guard<std::mutex> lock(p.prefetchLock);
    std::unordered_map<std::string, std::shared_ptr<PrefetchJob>>::iterator i = p.openJobs.find(key);
    if (i == p.openJobs.end() || i->second->state == PrefetchJob::running)
        return;      // a running job ends as done; the session end or the budget drops it
    if (i->second->state == PrefetchJob::done && i->second->ok)
        ++p.prefetchDropped;
    p.release(*i->second);
    p.openJobs.erase(i);
}

bool TreeFile::resolveParallel(Parallel &p, const std::string &logicalPath, Resolved &out) const
{
    std::string key = normalizePath(logicalPath);
    if (!looseRoot_.empty() && safeRelative(logicalPath))
    {
        std::string candidate = looseRoot_;
        if (candidate[candidate.size() - 1] != '/' && candidate[candidate.size() - 1] != '\\') candidate += '/';
        candidate += logicalPath;
        const LooseFileIndex::Answer answer = p.looseUsable ? p.loose.find(logicalPath) : LooseFileIndex::Answer::unknown;
        bool isFile;
        if (answer == LooseFileIndex::Answer::unknown)
        {
            ++p.looseProbes;
            std::error_code ec;
            isFile = std::filesystem::is_regular_file(std::filesystem::path(candidate), ec);
        }
        else
        {
            ++p.looseIndexAnswers;
            isFile = answer == LooseFileIndex::Answer::yes;
        }
        if (isFile)
        {
            out.archive = nullptr;
            out.entry = nullptr;
            out.priority = INT_MAX;
            out.looseFile = candidate;
            return true;
        }
    }
    // the first archive that has the name (the index); a directory source in front of it is probed as before
    const NameHashTable::Entry *hit = nullptr;
    size_t stop = sources_.size();
    if (p.namesReady)
    {
        ++p.archiveIndexLookups;
        hit = p.names.find(key.data(), key.size());
        if (hit)
            stop = hit->source;
    }
    for (size_t i = 0; i < stop; ++i)
    {
        const Source &s = sources_[i];
        if (s.tre)
        {
            if (p.namesReady)
                continue;   // the index says this archive does not have the name
            const TreeFileEntry *e = s.tre->find(key);
            if (e)
            {
                if (e->isTombstone()) return false;
                out.archive = s.tre.get();
                out.entry = e;
                out.priority = s.priority;
                out.looseFile.clear();
                return true;
            }
        }
        else
        {
            std::string candidate = s.dir;
            if (!candidate.empty() && candidate[candidate.size() - 1] != '/' && candidate[candidate.size() - 1] != '\\') candidate += '/';
            candidate += logicalPath;
            FILE *fp = fopen(candidate.c_str(), "rb");
            if (fp)
            {
                fclose(fp);
                out.archive = nullptr;
                out.entry = nullptr;
                out.priority = s.priority;
                out.looseFile = candidate;
                return true;
            }
        }
    }
    if (!hit)
        return false;
    const TreeFileEntry *e = static_cast<const TreeFileEntry *>(hit->payload);
    if (e->isTombstone()) return false;
    const Source &s = sources_[stop];
    out.archive = s.tre.get();
    out.entry = e;
    out.priority = s.priority;
    out.looseFile.clear();
    return true;
}

bool TreeFile::openParallel(Parallel &p, const std::string &path, std::vector<uint8_t> &out) const
{
    // (1) a file the asynchronous loader handed over (served once): its inflate ran on a worker
    std::unique_ptr<CachedFile> taken;
    {
        std::lock_guard<std::mutex> lock(caches_->cachedFilesMutex);
        if (caches_->haveCachedFiles)
        {
            std::map<std::string, std::unique_ptr<CachedFile>>::iterator i = caches_->cachedFiles.find(normalizePath(path));
            if (i != caches_->cachedFiles.end())
                taken = std::move(i->second);
        }
    }
    if (taken)
    {
        discardPrefetched(p, path);   // the loader's file serves this open: a read-ahead copy of it is not needed any more
        if (taken->expandJob)
        {
            ExpandJob &job = *taken->expandJob;
            std::unique_lock<std::mutex> lock(job.lock);
            if (job.state == ExpandJob::queued)
            {
                job.state = ExpandJob::taken;
                lock.unlock();
                ++p.expandInline;
                return expandCachedFile(*taken, out);
            }
            const bool waited = job.state == ExpandJob::running;
            while (job.state == ExpandJob::running)
                job.finished.wait(lock);
            if (job.state == ExpandJob::done && job.ok)
            {
                out.swap(job.bytes);
                job.state = ExpandJob::taken;
                ++(waited ? p.expandWaited : p.expandReady);
                return true;
            }
            job.state = ExpandJob::taken;
        }
        return expandCachedFile(*taken, out);
    }
    // (2) the search cache (its entries are never removed: expanded without holding the lock, so that a worker can look into it meanwhile)
    const CachedFile *cached = nullptr;
    {
        std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
        if (!caches_->searchCache.empty())
        {
            std::map<std::string, std::unique_ptr<CachedFile>>::const_iterator i = caches_->searchCache.find(normalizePath(path));
            if (i != caches_->searchCache.end())
                cached = i->second.get();
        }
    }
    if (cached)
    {
        if (takePrefetched(p, path, nullptr, PM_open, true, &out, nullptr))
            return true;
        return expandCachedFile(*cached, out);
    }
    // (3) the sources
    Resolved r;
    if (!resolve(path, r)) return false;
    if (r.archive)
    {
        if (takePrefetched(p, path, &r, PM_open, false, &out, nullptr))
            return true;
        return readResolved(r, out);
    }
    FILE *fp = fopen(r.looseFile.c_str(), "rb");
    if (!fp) return false;
    uint64_t sz = fileSize(fp);
    seekTo(fp, 0);
    out.resize((size_t)sz);
    bool ok = sz == 0 || fread(out.data(), 1, (size_t)sz, fp) == sz;
    fclose(fp);
    return ok;
}

bool TreeFile::readCachedFile(const std::string &p, CachedFile &out) const
{
    Resolved r;
    if (!resolve(p, r)) return false;
    // faster loading: the stored bytes a worker read ahead from this very archive entry
    if (r.archive)
        if (Parallel *const parallelState = parallel())
            if (takePrefetched(*parallelState, p, &r, PM_cachedFile, false, nullptr, &out))
                return true;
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
    uint64_t sz = fileSize(fp);
    seekTo(fp, 0);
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

void TreeFile::forEachSearchCacheFile(const std::function<void(const std::string &name, const CachedFile &file)> &visit) const
{
    std::lock_guard<std::mutex> lock(caches_->searchCacheMutex);
    for (std::map<std::string, std::unique_ptr<CachedFile>>::const_iterator i = caches_->searchCache.begin(); i != caches_->searchCache.end(); ++i)
        visit(i->first, *i->second);
}

// The key of every cache and tree lookup: the original's file name fix up (TreeFile::fixUpFileName): leading
// slashes and "./" / "../" prefixes dropped, ASCII lower case, '\' to '/', runs of slashes collapsed (TreeFileName::fixUp, which is tested
// in tests/sharedFileBound).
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
    Source s;
    s.priority = priority;
    s.order = nextOrder_++;
    s.tre = std::move(a);
    sources_.push_back(std::move(s));
    sortSources();
    mountOrder_.push_back(trePath);
    // faster loading: an archive mounted after setParallelLoading is mapped and indexed too (the search order changed: the index is rebuilt)
    if (Parallel *const parallelState = parallel())
    {
        if (parallelState->options.mappedArchives)
            for (size_t i = 0; i < sources_.size(); ++i)
                if (sources_[i].tre && !sources_[i].tre->isMapped() && sources_[i].tre->enableMappedReads())
                    ++parallelState->mappedArchives;
        rebuildArchiveIndex();
    }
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
    Source s;
    s.priority = priority;
    s.order = nextOrder_++;
    s.dir = directory;
    sources_.push_back(std::move(s));
    sortSources();
    rebuildArchiveIndex();   // faster loading (nothing on the v1.0 path)
}

bool TreeFile::resolve(const std::string &logicalPath, Resolved &out) const
{
    if (Parallel *const parallelState = parallel())
        return resolveParallel(*parallelState, logicalPath, out);   // faster loading
    std::string key = normalizePath(logicalPath);
    if (!looseRoot_.empty() && safeRelative(logicalPath))
    {
        std::string candidate = looseRoot_;
        if (candidate[candidate.size() - 1] != '/' && candidate[candidate.size() - 1] != '\\') candidate += '/';
        candidate += logicalPath;
        std::error_code ec;
        if (std::filesystem::is_regular_file(std::filesystem::path(candidate), ec))
        {
            out.archive = nullptr;
            out.entry = nullptr;
            out.priority = INT_MAX;
            out.looseFile = candidate;
            return true;
        }
    }
    for (size_t i = 0; i < sources_.size(); ++i)
    {
        const Source &s = sources_[i];
        if (s.tre)
        {
            const TreeFileEntry *e = s.tre->find(key);
            if (e)
            {
                if (e->isTombstone()) return false;   // a deletion marker
                out.archive = s.tre.get();
                out.entry = e;
                out.priority = s.priority;
                out.looseFile.clear();
                return true;
            }
        }
        else
        {
            std::string candidate = s.dir;
            if (!candidate.empty() && candidate[candidate.size() - 1] != '/' && candidate[candidate.size() - 1] != '\\') candidate += '/';
            candidate += logicalPath;
            FILE *fp = fopen(candidate.c_str(), "rb");
            if (fp)
            {
                fclose(fp);
                out.archive = nullptr;
                out.entry = nullptr;
                out.priority = s.priority;
                out.looseFile = candidate;
                return true;
            }
        }
    }
    return false;
}

bool TreeFile::exists(const std::string &p) const
{
    Resolved r;
    return resolve(p, r);
}

// (1) a file the asynchronous loader handed over is taken (the entry is emptied: it serves one open); (2) the search cache, the node of the
// highest priority (SearchCache::open: a copy of the bytes); (3) the sources
bool TreeFile::open(const std::string &p, std::vector<uint8_t> &out) const
{
    FrameStutter::Scope stutterScope("file", p.c_str());        // diagnostics: the main thread's file opens of a long frame (the slowest one named)
    if (Parallel *const parallelState = parallel())
        return openParallel(*parallelState, p, out);   // faster loading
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
    uint64_t sz = fileSize(fp);
    seekTo(fp, 0);
    out.resize((size_t)sz);
    bool ok = sz == 0 || fread(out.data(), 1, (size_t)sz, fp) == sz;
    fclose(fp);
    return ok;
}
