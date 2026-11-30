// LooseFileIndex.cpp -- see LooseFileIndex.h (improvement, no original counterpart).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "LooseFileIndex.h"

#include <vector>

namespace
{
    const size_t kMaximumFiles = 1000000;     // a larger tree is not indexed
    const int kMaximumDepth = 64;
    const unsigned long long kMinimumRebuildIntervalMs = 20;   // a tree that changes all the time is enumerated at most this often

    // the characters a name part may have for the index to decide it (everything else is probed)
    bool isPlainNameCharacter(char c)
    {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
            return true;
        switch (c)
        {
            case '_': case '-': case '.': case ' ': case '+': case '(': case ')': case ',': case '#': case '&': case '\'': case '@': case '!':
            case '$': case '%': case '=': case '[': case ']': case '{': case '}': case '^': case '`': case ';':
                return true;
            default:
                return false;
        }
    }

    std::wstring widen(const std::string &text)
    {
        if (text.empty())
            return std::wstring();
        const int length = MultiByteToWideChar(CP_ACP, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring wide(static_cast<size_t>(length > 0 ? length : 0), L'\0');
        if (length > 0)
            MultiByteToWideChar(CP_ACP, 0, text.data(), static_cast<int>(text.size()), &wide[0], length);
        return wide;
    }

    // false: the tree cannot be indexed at all (too deep, too many files, the root cannot be enumerated).  What the index cannot model exactly in one
    // directory makes that directory uncertain (every query at or below it is probed); the rest of the tree stays indexed.
    bool enumerateDirectory(const std::wstring &directory, const std::string &prefix, int depth, std::unordered_set<std::string> &files,
                            std::unordered_set<std::string> &uncertain)
    {
        if (depth > kMaximumDepth)
            return false;
        const std::string directoryKey = prefix.empty() ? std::string() : prefix.substr(0, prefix.size() - 1);
        WIN32_FIND_DATAW data;
        const std::wstring pattern = directory + L"\\*";
        HANDLE find = FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &data, FindExSearchNameMatch, nullptr, FIND_FIRST_EX_LARGE_FETCH);
        if (find == INVALID_HANDLE_VALUE)
        {
            const DWORD error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND)
                return true;                      // an empty directory
            if (depth == 0)
                return false;
            uncertain.insert(directoryKey);       // e.g. access denied: the probe decides
            return true;
        }
        bool ok = true;
        do
        {
            const wchar_t *name = data.cFileName;
            if ((name[0] == L'.' && name[1] == 0) || (name[0] == L'.' && name[1] == L'.' && name[2] == 0))
                continue;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)
            {
                uncertain.insert(directoryKey);   // a link: the probe would follow it, the index does not
                continue;
            }
            std::string key = prefix;
            bool plain = true;
            for (const wchar_t *p = name; *p; ++p)
            {
                if (*p >= 0x80)
                {
                    plain = false;                // non-ASCII: the file system's case folding is not modelled (it may match an ASCII spelling)
                    break;
                }
                char c = static_cast<char>(*p);
                if (c >= 'A' && c <= 'Z')
                    c = static_cast<char>(c + 32);
                key.push_back(c);
            }
            if (!plain)
            {
                uncertain.insert(directoryKey);
                continue;
            }
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
                if (!enumerateDirectory(directory + L"\\" + name, key + "/", depth + 1, files, uncertain))
                {
                    ok = false;
                    break;
                }
            }
            else
            {
                files.insert(key);
                if (files.size() > kMaximumFiles)
                {
                    ok = false;
                    break;
                }
            }
        } while (FindNextFileW(find, &data));
        if (ok && GetLastError() != ERROR_NO_MORE_FILES)
        {
            if (depth == 0)
                ok = false;
            else
                uncertain.insert(directoryKey);   // the listing broke off: the probe decides
        }
        FindClose(find);
        return ok;
    }
}

LooseFileIndex::LooseFileIndex()
: m_change(INVALID_HANDLE_VALUE), m_usable(false), m_rebuilding(false), m_rebuildRequested(false), m_stopRebuilder(false), m_generation(0), m_rebuilds(0),
  m_lastRebuildTick(0)
{
}

LooseFileIndex::~LooseFileIndex()
{
    stopRebuilder();
    if (m_change != INVALID_HANDLE_VALUE)
        FindCloseChangeNotification(static_cast<HANDLE>(m_change));
}

void LooseFileIndex::stopRebuilder() const
{
    std::thread thread;
    {
        std::lock_guard<std::mutex> lock(m_rebuilderLock);
        m_stopRebuilder = true;
        thread.swap(m_rebuilder);
    }
    m_rebuilderWake.notify_all();
    if (thread.joinable())
        thread.join();
    std::lock_guard<std::mutex> lock(m_rebuilderLock);
    m_stopRebuilder = false;
    m_rebuildRequested = false;
}

bool LooseFileIndex::open(const std::string &root)
{
    stopRebuilder();
    std::unique_lock<std::shared_mutex> lock(m_lock);
    m_usable = false;
    m_rebuilding = false;
    m_tree = Tree();
    if (m_change != INVALID_HANDLE_VALUE)
    {
        FindCloseChangeNotification(static_cast<HANDLE>(m_change));
        m_change = INVALID_HANDLE_VALUE;
    }
    m_root = root;
    while (!m_root.empty() && (m_root.back() == '/' || m_root.back() == '\\'))
        m_root.pop_back();
    if (m_root.empty())
        return false;
    const DWORD attributes = GetFileAttributesW(widen(m_root).c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY))
        return false;
    // armed BEFORE the first enumeration: a change while it runs signals the handle, and the next query has the tree enumerated again
    HANDLE change = FindFirstChangeNotificationW(widen(m_root).c_str(), TRUE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME);
    if (change == INVALID_HANDLE_VALUE)
        return false;
    m_change = change;
    Tree tree;
    if (!enumerate(tree))
        return false;
    m_tree.files.swap(tree.files);
    m_tree.uncertainDirectories.swap(tree.uncertainDirectories);
    m_lastRebuildTick = GetTickCount64();
    m_usable = true;
    return true;
}

bool LooseFileIndex::enumerate(Tree &tree) const
{
    tree.files.clear();
    tree.uncertainDirectories.clear();
    tree.files.reserve(1024);
    return enumerateDirectory(widen(m_root), std::string(), 0, tree.files, tree.uncertainDirectories);
}

void LooseFileIndex::startRebuild() const
{
    {
        std::lock_guard<std::mutex> lock(m_rebuilderLock);
        if (!m_rebuilder.joinable())
        {
            try
            {
                m_rebuilder = std::thread([this]() { rebuilderLoop(); });
            }
            catch (...)
            {
                m_usable = false;       // no thread: every query probes from now on
                m_rebuilding = false;
                return;
            }
        }
        m_rebuildRequested = true;
    }
    m_rebuilderWake.notify_one();
}

// The background thread (one for the life of the index: Windows cancels the pending I/O of a thread that exits, and the notification's re-arm is such
// an I/O -- a cancelled one signals the handle at once).  The queries answer unknown (their callers probe, as v1.0 does) until the new tree is in
// place, so none of them waits for an enumeration (a client directory of ~15,000 files takes tens of milliseconds to enumerate,
// which would be a hitch of the querying thread -- usually the main thread -- after every file created, renamed or deleted anywhere below it).
void LooseFileIndex::rebuilderLoop() const
{
    for (;;)
    {
        {
            std::unique_lock<std::mutex> lock(m_rebuilderLock);
            m_rebuilderWake.wait(lock, [this]() { return m_stopRebuilder || m_rebuildRequested; });
            if (m_stopRebuilder)
                return;
            m_rebuildRequested = false;
        }
        rebuild();
    }
}

void LooseFileIndex::rebuild() const
{
    // a tree that changes all the time is enumerated at most every kMinimumRebuildIntervalMs (the changes of a burst are taken together)
    const unsigned long long since = GetTickCount64() - m_lastRebuildTick;
    if (since < kMinimumRebuildIntervalMs)
        Sleep(static_cast<DWORD>(kMinimumRebuildIntervalMs - since));
    // re-armed BEFORE the enumeration: a change while it runs signals the handle again, and the queries after it have the tree enumerated again
    bool ok = FindNextChangeNotification(static_cast<HANDLE>(m_change)) != 0;
    Tree tree;
    if (ok)
        ok = enumerate(tree);
    {
        std::unique_lock<std::shared_mutex> lock(m_lock);
        if (ok)
        {
            m_tree.files.swap(tree.files);
            m_tree.uncertainDirectories.swap(tree.uncertainDirectories);
        }
        else
            m_usable = false;
    }
    if (ok)
    {
        m_lastRebuildTick = GetTickCount64();
        ++m_generation;
        ++m_rebuilds;
    }
    m_rebuilding = false;   // last: a query that sees false reads the new tree (or finds the index unusable)
}

bool LooseFileIndex::canonicalize(const std::string &relativePath, std::string &key)
{
    key.clear();
    key.reserve(relativePath.size());
    for (size_t i = 0; i < relativePath.size(); ++i)
    {
        char c = relativePath[i];
        if (c == '/' || c == '\\')
        {
            if (key.empty())
                return false;                              // a leading separator (resolve does not probe those anyway)
            if (key.back() == '/')
                continue;                                  // a run of separators is one
            const char last = key.back();
            if (last == '.' || last == ' ')
                return false;                              // Windows drops trailing dots and spaces of a part ("." parts included)
            key.push_back('/');
            continue;
        }
        if (!isPlainNameCharacter(c))
            return false;
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c + 32);
        key.push_back(c);
    }
    if (key.empty() || key.back() == '/' || key.back() == '.' || key.back() == ' ')
        return false;
    return true;
}

LooseFileIndex::Answer LooseFileIndex::find(const std::string &relativePath) const
{
    if (!m_usable.load())
        return Answer::unknown;
    std::string key;
    if (!canonicalize(relativePath, key))
        return Answer::unknown;
    if (m_root.size() + 1 + relativePath.size() >= MAX_PATH)
        return Answer::unknown;
    // the order matters: the notification first, then the rebuild flag (a rebuild sets the flag before it re-arms the notification, and clears it
    // only once the tree it enumerated after the re-arm is in place)
    if (WaitForSingleObject(static_cast<HANDLE>(m_change), 0) == WAIT_OBJECT_0)
    {
        bool expected = false;
        if (m_rebuilding.compare_exchange_strong(expected, true))
            startRebuild();
        return Answer::unknown;
    }
    if (m_rebuilding.load())
        return Answer::unknown;
    std::shared_lock<std::shared_mutex> lock(m_lock);
    if (!m_usable.load())
        return Answer::unknown;
    if (!m_tree.uncertainDirectories.empty())
    {
        // the root and every directory on the way
        if (m_tree.uncertainDirectories.count(std::string()))
            return Answer::unknown;
        for (std::string::size_type at = key.find('/'); at != std::string::npos; at = key.find('/', at + 1))
            if (m_tree.uncertainDirectories.count(key.substr(0, at)))
                return Answer::unknown;
    }
    return m_tree.files.count(key) ? Answer::yes : Answer::no;
}

size_t LooseFileIndex::getNumberOfFiles() const
{
    std::shared_lock<std::shared_mutex> lock(m_lock);
    return m_tree.files.size();
}

size_t LooseFileIndex::getNumberOfUncertainDirectories() const
{
    std::shared_lock<std::shared_mutex> lock(m_lock);
    return m_tree.uncertainDirectories.size();
}
