// test-isolation.  See ProfileRoot.h.
#include "ProfileRoot.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <cstdio>
#include <string>
#include <vector>

const char *const ProfileRoot::kEnvironmentVariable = "SWG_RECON_PROFILE_ROOT";
const char *const ProfileRoot::kMarkerFileName = ".swg-profile-root";
const char *const ProfileRoot::kDoneMarkerFileName = ".swg-profile-root-done";
const char *const ProfileRoot::kMachineOptionsFileName = "swgemu_machineoptions.iff";
const char *const ProfileRoot::kMachineOptionsEnvironmentVariable = "SWG_RECON_MACHINE_OPTIONS";

namespace
{
    std::string s_activeRoot;
    std::string s_removeWhenDone;     // an automatic root: removed by finishRun after a run that ended with exit code 0

    // the seed never copies more than this (a mistaken install directory must not fill the disk)
    const unsigned long long kMaxSeedBytes = 256ull * 1024ull * 1024ull;

    std::string lowered(std::string text)
    {
        for (size_t i = 0; i < text.size(); ++i)
            if (text[i] >= 'A' && text[i] <= 'Z')
                text[i] = static_cast<char>(text[i] - 'A' + 'a');
        return text;
    }

    std::string joinPath(const std::string &directory, const std::string &name) { return directory + "\\" + name; }

    bool fileAttributes(const std::string &path, DWORD &attributes)
    {
        attributes = GetFileAttributesA(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES;
    }

    bool isDirectoryAttribute(DWORD attributes) { return (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0; }
    bool isReparseAttribute(DWORD attributes) { return (attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0; }

    bool samePath(const std::string &a, const std::string &b) { return lowered(a) == lowered(b); }

    // child is strictly below parent (both absolute, normalised, no trailing separator)
    bool isInside(const std::string &child, const std::string &parent)
    {
        const std::string c = lowered(child);
        std::string p = lowered(parent);
        p += "\\";
        return c.size() > p.size() && c.compare(0, p.size(), p) == 0;
    }

    bool hasExtension(const std::string &name, const char *extension)
    {
        const std::string n = lowered(name);
        const std::string e = lowered(extension);
        return n.size() > e.size() && n.compare(n.size() - e.size(), e.size(), e) == 0;
    }

    bool createDirectories(const std::string &path)
    {
        DWORD attributes = 0;
        if (fileAttributes(path, attributes))
            return isDirectoryAttribute(attributes);
        const size_t slash = path.find_last_of('\\');
        if (slash != std::string::npos && slash > 2)
            if (!createDirectories(path.substr(0, slash)))
                return false;
        if (CreateDirectoryA(path.c_str(), nullptr))
            return true;
        return GetLastError() == ERROR_ALREADY_EXISTS;
    }

    bool deleteFileRetrying(const std::string &path)
    {
        for (int attempt = 0; attempt < 6; ++attempt)
        {
            SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileA(path.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND)
                return true;
            Sleep(25);        // a client that has just exited can still hold the file for a moment
        }
        return false;
    }

    bool removeDirectoryRetrying(const std::string &path)
    {
        for (int attempt = 0; attempt < 6; ++attempt)
        {
            SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_DIRECTORY);
            if (RemoveDirectoryA(path.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND)
                return true;
            Sleep(25);
        }
        return false;
    }

    // the names below a directory (not . and ..)
    bool listDirectory(const std::string &directory, std::vector<WIN32_FIND_DATAA> &entries)
    {
        WIN32_FIND_DATAA data;
        HANDLE const find = FindFirstFileA(joinPath(directory, "*").c_str(), &data);
        if (find == INVALID_HANDLE_VALUE)
            return GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;
        do
        {
            if (strcmp(data.cFileName, ".") != 0 && strcmp(data.cFileName, "..") != 0)
                entries.push_back(data);
        } while (FindNextFileA(find, &data));
        FindClose(find);
        return true;
    }

    bool emptyDirectory(const std::string &directory)
    {
        std::vector<WIN32_FIND_DATAA> entries;
        if (!listDirectory(directory, entries))
            return false;
        bool ok = true;
        for (size_t i = 0; i < entries.size(); ++i)
            ok = ProfileRoot::removeTreeNoFollow(joinPath(directory, entries[i].cFileName)) && ok;
        return ok;
    }

    // removes a profile root.  The markers go last: a removal that stops half way (a file the process still has open) must leave a directory that is still recognised as a
    // profile root, or nobody would ever remove the rest
    bool removeRootDirectory(const std::string &directory)
    {
        std::vector<WIN32_FIND_DATAA> entries;
        if (!listDirectory(directory, entries))
            return false;
        bool ok = true;
        for (size_t i = 0; i < entries.size(); ++i)
        {
            const std::string name = entries[i].cFileName;
            if (name == ProfileRoot::kMarkerFileName || name == ProfileRoot::kDoneMarkerFileName)
                continue;
            ok = ProfileRoot::removeTreeNoFollow(joinPath(directory, name)) && ok;
        }
        if (!ok)
            return false;
        deleteFileRetrying(joinPath(directory, ProfileRoot::kDoneMarkerFileName));
        deleteFileRetrying(joinPath(directory, ProfileRoot::kMarkerFileName));
        return removeDirectoryRetrying(directory);
    }

    bool isEmptyDirectory(const std::string &directory)
    {
        std::vector<WIN32_FIND_DATAA> entries;
        return listDirectory(directory, entries) && entries.empty();
    }

    bool copyTree(const std::string &from, const std::string &to, ProfileRoot::Result &result, std::string &error)
    {
        if (!createDirectories(to))
        {
            error = "cannot create " + to;
            return false;
        }
        ++result.directoriesCopied;
        std::vector<WIN32_FIND_DATAA> entries;
        if (!listDirectory(from, entries))
        {
            error = "cannot list " + from;
            return false;
        }
        for (size_t i = 0; i < entries.size(); ++i)
        {
            const WIN32_FIND_DATAA &entry = entries[i];
            const std::string source = joinPath(from, entry.cFileName);
            const std::string target = joinPath(to, entry.cFileName);
            if (isReparseAttribute(entry.dwFileAttributes))
            {
                ++result.skippedLinks;        // never follow a link out of the install
                continue;
            }
            if (isDirectoryAttribute(entry.dwFileAttributes))
            {
                if (!copyTree(source, target, result, error))
                    return false;
                continue;
            }
            const unsigned long long size = (static_cast<unsigned long long>(entry.nFileSizeHigh) << 32) | entry.nFileSizeLow;
            if (result.bytesCopied + size > kMaxSeedBytes)
            {
                error = "the seed of the profile root would exceed 256 MB at " + source + " (is " + from + " really an install directory?)";
                return false;
            }
            if (!CopyFileA(source.c_str(), target.c_str(), FALSE))
            {
                error = "cannot copy " + source + " (error " + std::to_string(GetLastError()) + ")";
                return false;
            }
            SetFileAttributesA(target.c_str(), FILE_ATTRIBUTE_NORMAL);       // a read-only original must not make the copy undeletable
            ++result.filesCopied;
            result.bytesCopied += size;
        }
        return true;
    }

    bool seedFromInstall(const std::string &install, const std::string &root, const ProfileRoot::SeedOptions &seed, ProfileRoot::Result &result)
    {
        std::vector<WIN32_FIND_DATAA> entries;
        if (!listDirectory(install, entries))
        {
            result.error = "cannot list the install directory " + install;
            return false;
        }
        for (size_t i = 0; i < entries.size(); ++i)
        {
            const WIN32_FIND_DATAA &entry = entries[i];
            const std::string name = entry.cFileName;
            if (isReparseAttribute(entry.dwFileAttributes))
            {
                ++result.skippedLinks;
                continue;
            }
            if (isDirectoryAttribute(entry.dwFileAttributes))
            {
                if (lowered(name) == "profiles")
                    continue;                                   // the point of the root: no profile of the install is visible
                if (!copyTree(joinPath(install, name), joinPath(root, name), result, result.error))
                    return false;
                continue;
            }
            // top level files: the configuration, the option file the client reads at start (machine options), the DLLs it loads from the working directory
            if (!hasExtension(name, ".cfg") && !hasExtension(name, ".iff") && !hasExtension(name, ".dll"))
                continue;
            // the install's machine options are the player's (the Options window saves them there): only MO_install copies them
            if (lowered(name) == ProfileRoot::kMachineOptionsFileName && seed.machineOptions != ProfileRoot::SeedOptions::MO_install)
                continue;
            const unsigned long long size = (static_cast<unsigned long long>(entry.nFileSizeHigh) << 32) | entry.nFileSizeLow;
            if (result.bytesCopied + size > kMaxSeedBytes)
            {
                result.error = "the seed of the profile root would exceed 256 MB at " + joinPath(install, name);
                return false;
            }
            const std::string target = joinPath(root, name);
            if (!CopyFileA(joinPath(install, name).c_str(), target.c_str(), FALSE))
            {
                result.error = "cannot copy " + joinPath(install, name) + " (error " + std::to_string(GetLastError()) + ")";
                return false;
            }
            SetFileAttributesA(target.c_str(), FILE_ATTRIBUTE_NORMAL);
            ++result.filesCopied;
            result.bytesCopied += size;
        }
        return true;
    }

    // the process id in the name of an automatic root ("run_<pid>_<tick>"): true unless that process is known to be gone (a name that does not parse counts as running)
    bool ownerIsRunning(const std::string &directoryName)
    {
        if (directoryName.compare(0, 4, "run_") != 0)
            return true;
        const unsigned long pid = strtoul(directoryName.c_str() + 4, nullptr, 10);
        if (pid == 0)
            return true;
        HANDLE const process = OpenProcess(SYNCHRONIZE, FALSE, pid);
        if (process == nullptr)
            return GetLastError() != ERROR_INVALID_PARAMETER;       // no such process id; any other error (access) leaves it alone
        const bool exited = WaitForSingleObject(process, 0) == WAIT_OBJECT_0;
        CloseHandle(process);
        return !exited;
    }

    bool writeMarker(const std::string &root, const std::string &install)
    {
        HANDLE const file = CreateFileA(joinPath(root, ProfileRoot::kMarkerFileName).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        const std::string text = "SwgClient_r profile root: created from the install directory " + install + "\r\nThe client empties this directory when it starts with it again.\r\n";
        DWORD written = 0;
        const BOOL ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
        CloseHandle(file);
        return ok != FALSE;
    }
}

std::string ProfileRoot::absolutePath(const std::string &path)
{
    if (path.empty())
        return std::string();
    char buffer[1024];
    std::string result = _fullpath(buffer, path.c_str(), sizeof(buffer)) ? std::string(buffer) : path;
    for (size_t i = 0; i < result.size(); ++i)
        if (result[i] == '/')
            result[i] = '\\';
    while (result.size() > 3 && result[result.size() - 1] == '\\')
        result.erase(result.size() - 1);
    return result;
}

bool ProfileRoot::isAbsolutePath(const std::string &path)
{
    if (path.empty())
        return false;
    if (path[0] == '\\' || path[0] == '/')
        return true;
    return path.size() >= 3 && path[1] == ':' && (path[2] == '\\' || path[2] == '/');
}

std::string ProfileRoot::resolveInstallPath(const std::string &installDirectory, const std::string &path)
{
    if (path.empty() || installDirectory.empty() || isAbsolutePath(path))
        return path;
    std::string base = installDirectory;
    while (!base.empty() && (base[base.size() - 1] == '\\' || base[base.size() - 1] == '/'))
        base.erase(base.size() - 1);
    return base + "\\" + path;
}

ProfileRoot::SeedOptions ProfileRoot::machineOptionsFromValue(const std::string &value)
{
    SeedOptions seed;
    const std::string lower = lowered(value);
    if (lower.empty() || lower == "defaults")
        seed.machineOptions = SeedOptions::MO_defaults;
    else if (lower == "install")
        seed.machineOptions = SeedOptions::MO_install;
    else
    {
        seed.machineOptions = SeedOptions::MO_file;
        seed.machineOptionsFile = value;
    }
    return seed;
}

ProfileRoot::Result ProfileRoot::prepare(const std::string &installDirectory, const std::string &rootDirectory)
{
    return prepare(installDirectory, rootDirectory, SeedOptions());
}

ProfileRoot::Result ProfileRoot::prepare(const std::string &installDirectory, const std::string &rootDirectory, const SeedOptions &seed)
{
    Result result;
    result.installDirectory = absolutePath(installDirectory);
    result.root = absolutePath(rootDirectory);
    if (result.installDirectory.empty() || result.root.empty())
    {
        result.error = "the profile root and the install directory must both be given";
        return result;
    }
    DWORD installAttributes = 0;
    if (!fileAttributes(result.installDirectory, installAttributes) || !isDirectoryAttribute(installAttributes))
    {
        result.error = "the install directory " + result.installDirectory + " does not exist";
        return result;
    }
    // a drive root ("C:\") or anything shorter is never a profile root (the shortest is "C:\x")
    if (result.root.size() < 4)
    {
        result.error = "the profile root " + result.root + " is a drive root";
        return result;
    }
    if (samePath(result.root, result.installDirectory) || isInside(result.root, result.installDirectory) || isInside(result.installDirectory, result.root))
    {
        result.error = "the profile root " + result.root + " must be a directory of its own, outside the install directory " + result.installDirectory + " and not containing it";
        return result;
    }

    DWORD attributes = 0;
    if (fileAttributes(result.root, attributes))
    {
        if (!isDirectoryAttribute(attributes) || isReparseAttribute(attributes))
        {
            result.error = "the profile root " + result.root + " is not a plain directory";
            return result;
        }
        DWORD markerAttributes = 0;
        if (fileAttributes(joinPath(result.root, kMarkerFileName), markerAttributes))
        {
            if (!emptyDirectory(result.root))                   // the content of an earlier run (a marked root only)
            {
                result.error = "cannot empty the profile root " + result.root + " of the earlier run";
                return result;
            }
            result.reset = true;
        }
        else if (!isEmptyDirectory(result.root))
        {
            result.error = "the profile root " + result.root + " is not empty and was not created by a client (no " + kMarkerFileName + "): not touching it";
            return result;
        }
    }
    else if (!createDirectories(result.root))
    {
        result.error = "cannot create the profile root " + result.root;
        return result;
    }
    if (!writeMarker(result.root, result.installDirectory))     // first: a seed that stops half way is still recognised (and emptied) by the next run
    {
        result.error = "cannot write " + joinPath(result.root, kMarkerFileName);
        return result;
    }
    // an MO_file that is not there is refused before anything is seeded (a test that names its baseline must not silently run on the defaults)
    std::string machineOptionsSource;
    if (seed.machineOptions == SeedOptions::MO_file)
    {
        machineOptionsSource = absolutePath(seed.machineOptionsFile);
        DWORD sourceAttributes = 0;
        if (machineOptionsSource.empty() || !fileAttributes(machineOptionsSource, sourceAttributes) || isDirectoryAttribute(sourceAttributes))
        {
            result.error = "the machine options file " + (machineOptionsSource.empty() ? seed.machineOptionsFile : machineOptionsSource) + " does not exist";
            return result;
        }
    }
    if (!seedFromInstall(result.installDirectory, result.root, seed, result))
        return result;
    const std::string target = joinPath(result.root, kMachineOptionsFileName);
    switch (seed.machineOptions)
    {
    case SeedOptions::MO_install:
    {
        DWORD attributes2 = 0;
        result.machineOptions = fileAttributes(target, attributes2) ? "the install's " + std::string(kMachineOptionsFileName) : "none (the install has no " + std::string(kMachineOptionsFileName) + ")";
        break;
    }
    case SeedOptions::MO_defaults:
        result.machineOptions = "the defaults (no " + std::string(kMachineOptionsFileName) + "; the install's file is not used)";
        break;
    case SeedOptions::MO_file:
    {
        if (!CopyFileA(machineOptionsSource.c_str(), target.c_str(), FALSE))
        {
            result.error = "cannot copy the machine options " + machineOptionsSource + " (error " + std::to_string(GetLastError()) + ")";
            return result;
        }
        SetFileAttributesA(target.c_str(), FILE_ATTRIBUTE_NORMAL);
        ++result.filesCopied;
        result.machineOptions = "a copy of " + machineOptionsSource + " (the install's file is not used)";
        break;
    }
    }
    result.ok = true;
    return result;
}

void ProfileRoot::setActiveRoot(const std::string &root) { s_activeRoot = root; }
const std::string &ProfileRoot::activeRoot() { return s_activeRoot; }

std::string ProfileRoot::automaticRootPath()
{
    char temp[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temp) == 0)
        return std::string();
    return absolutePath(std::string(temp) + "swg_client_runs\\run_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId())) + "_" +
                        std::to_string(static_cast<unsigned long long>(GetTickCount64())));
}

unsigned ProfileRoot::removeStaleRoots(const std::string &parent, unsigned maxAgeHours)
{
    std::vector<WIN32_FIND_DATAA> entries;
    if (!listDirectory(parent, entries))
        return 0;
    FILETIME nowFileTime;
    GetSystemTimeAsFileTime(&nowFileTime);
    ULARGE_INTEGER now;
    now.LowPart = nowFileTime.dwLowDateTime;
    now.HighPart = nowFileTime.dwHighDateTime;
    const unsigned long long maxAge = static_cast<unsigned long long>(maxAgeHours) * 3600ull * 10000000ull;      // 100 ns units
    unsigned removed = 0;
    for (size_t i = 0; i < entries.size(); ++i)
    {
        const WIN32_FIND_DATAA &entry = entries[i];
        if (!isDirectoryAttribute(entry.dwFileAttributes) || isReparseAttribute(entry.dwFileAttributes))
            continue;
        const std::string directory = joinPath(parent, entry.cFileName);
        DWORD markerAttributes = 0;
        if (!fileAttributes(joinPath(directory, kMarkerFileName), markerAttributes))
            continue;                                           // not a profile root: not ours to remove
        ULARGE_INTEGER written;
        written.LowPart = entry.ftLastWriteTime.dwLowDateTime;
        written.HighPart = entry.ftLastWriteTime.dwHighDateTime;
        const bool old = now.QuadPart > written.QuadPart && now.QuadPart - written.QuadPart > maxAge;
        // the leftover of a run that ended well (finishRun could not remove what the process still had loaded or open): goes as soon as its process is gone
        const bool finished = fileAttributes(joinPath(directory, kDoneMarkerFileName), markerAttributes) && !ownerIsRunning(entry.cFileName);
        if ((old || finished) && removeRootDirectory(directory))
            ++removed;
    }
    return removed;
}

void ProfileRoot::removeRootWhenDone(const std::string &root) { s_removeWhenDone = root; }

void ProfileRoot::finishRun(int exitCode)
{
    if (s_removeWhenDone.empty())
        return;
    if (exitCode != 0)
    {
        std::fprintf(stdout, "SwgClient_r: exit code %d; the profile root of this run is kept (log, profile, option files): %s\n", exitCode, s_removeWhenDone.c_str());
        std::fflush(stdout);
        return;
    }
    const std::string root = s_removeWhenDone;
    s_removeWhenDone.clear();
    s_activeRoot.clear();
    // the working directory is the root: leave it (a directory that is a process's working directory cannot be removed)
    char temp[MAX_PATH];
    if (GetTempPathA(MAX_PATH, temp) != 0)
        SetCurrentDirectoryA(temp);
    if (!removeRootDirectory(root))
    {
        // the process still has DLLs of the root loaded (dpvs.dll, the plugin's s207_r.dll) and files open: they cannot go before the process does.  The root stays with its
        // two markers; the next run's removeStaleRoots removes it as soon as this process is gone
        writeMarker(root, std::string("(finished run)"));
        HANDLE const done = CreateFileA(joinPath(root, kDoneMarkerFileName).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (done != INVALID_HANDLE_VALUE)
            CloseHandle(done);
    }
}

bool ProfileRoot::removeTreeNoFollow(const std::string &path)
{
    DWORD attributes = 0;
    if (!fileAttributes(path, attributes))
        return true;                                            // nothing there
    if (isReparseAttribute(attributes))
    {
        // a junction / symbolic link: remove the link itself, never its target
        return isDirectoryAttribute(attributes) ? removeDirectoryRetrying(path) : deleteFileRetrying(path);
    }
    if (!isDirectoryAttribute(attributes))
        return deleteFileRetrying(path);
    bool ok = emptyDirectory(path);
    ok = removeDirectoryRetrying(path) && ok;
    return ok;
}
