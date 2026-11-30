// profile_root_test.cpp -- ProfileRoot (src/game/client/application/SwgClient/ProfileRoot.cpp) and the --profile-root option of CommandLine.
// A fake install directory is built under %TEMP%; every expectation is hand-derived from ProfileRoot.h (nothing here is compared with the code under test).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdio>
#include <string>
#include <vector>

#include "CommandLine.h"
#include "ProfileRoot.h"

namespace
{
    int g_checks = 0;
    int g_failures = 0;

#define CHECK(cond)                                                                                 \
    do {                                                                                            \
        ++g_checks;                                                                                 \
        if (!(cond)) { ++g_failures; std::printf("FAIL line %d: %s\n", __LINE__, #cond); }          \
    } while (0)

    std::string join(const std::string &a, const std::string &b) { return a + "\\" + b; }
    bool exists(const std::string &path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }
    bool isDirectory(const std::string &path)
    {
        const DWORD a = GetFileAttributesA(path.c_str());
        return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    }

    void makeDirectories(const std::string &path)
    {
        const size_t slash = path.find_last_of('\\');
        if (slash != std::string::npos && slash > 2 && !isDirectory(path.substr(0, slash)))
            makeDirectories(path.substr(0, slash));
        CreateDirectoryA(path.c_str(), nullptr);
    }

    void writeFile(const std::string &path, const std::string &text)
    {
        makeDirectories(path.substr(0, path.find_last_of('\\')));
        FILE *const f = std::fopen(path.c_str(), "wb");
        if (!f)
        {
            std::printf("cannot write %s\n", path.c_str());
            ++g_failures;
            return;
        }
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }

    std::string readFile(const std::string &path)
    {
        std::string text;
        if (FILE *const f = std::fopen(path.c_str(), "rb"))
        {
            char buffer[512];
            size_t n;
            while ((n = std::fread(buffer, 1, sizeof(buffer), f)) > 0)
                text.append(buffer, n);
            std::fclose(f);
        }
        return text;
    }

    std::string uniqueBase()
    {
        char temp[MAX_PATH];
        GetTempPathA(MAX_PATH, temp);
        return ProfileRoot::absolutePath(std::string(temp) + "w22_02_profile_root_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId())));
    }

    // the layout of the reference install, small: configuration, option file, DLLs, archives and executables (not copied), profiles/ (not copied), loose directories (copied)
    void buildInstall(const std::string &install)
    {
        writeFile(join(install, "swgemu.cfg"), ".include \"options.cfg\"\r\n");
        writeFile(join(install, "options.cfg"), "[ClientGame]\r\n\tskipIntro=1\r\n");
        writeFile(join(install, "swgemu_machineoptions.iff"), "FORM-machine-options");
        writeFile(join(install, "dpvs.dll"), "not really a dll");
        writeFile(join(install, "data_static_mesh_00.tre"), "an archive");
        writeFile(join(install, "SWGEmu.exe"), "an executable");
        writeFile(join(install, "characterlist_trav.txt"), "a character list");
        writeFile(join(install, "exitchain_debug.txt"), "debug");
        writeFile(join(install, "profiles\\default_temporary\\281474993649994.opt"), "the shared option file");
        writeFile(join(install, "profiles\\trav\\chat_colors.iff"), "colours");
        writeFile(join(install, "string\\en\\live_motd.stf"), "a string table");
        writeFile(join(install, "texture\\loading\\space\\images\\load.dds"), "a texture");
        writeFile(join(install, "miles\\mssmp3.asi"), "an audio filter");
    }
}

int main()
{
    const std::string base = uniqueBase();
    ProfileRoot::removeTreeNoFollow(base);
    const std::string install = join(base, "install");
    const std::string root = join(base, "run");
    buildInstall(install);

    // ---- paths ----
    CHECK(ProfileRoot::isAbsolutePath("C:\\x\\y") && ProfileRoot::isAbsolutePath("c:/x") && ProfileRoot::isAbsolutePath("\\\\server\\share") && ProfileRoot::isAbsolutePath("/x"));
    CHECK(!ProfileRoot::isAbsolutePath("data/x.tre") && !ProfileRoot::isAbsolutePath("x.tre") && !ProfileRoot::isAbsolutePath("") && !ProfileRoot::isAbsolutePath("C:x"));
    CHECK(ProfileRoot::resolveInstallPath("C:\\inst", "data/x.tre") == "C:\\inst\\data/x.tre");
    CHECK(ProfileRoot::resolveInstallPath("C:\\inst\\", "x.tre") == "C:\\inst\\x.tre");
    CHECK(ProfileRoot::resolveInstallPath("C:\\inst", "D:\\other\\x.tre") == "D:\\other\\x.tre");
    CHECK(ProfileRoot::resolveInstallPath("", "x.tre") == "x.tre");                       // no profile root: the path stays relative to the working directory, as before
    CHECK(ProfileRoot::absolutePath("C:/a/b/../c/") == "C:\\a\\c");
    CHECK(ProfileRoot::absolutePath("") == "");

    // ---- a new root ----
    ProfileRoot::Result r = ProfileRoot::prepare(install, root);
    CHECK(r.ok);
    if (!r.ok)
        std::printf("  error: %s\n", r.error.c_str());
    CHECK(r.root == root && r.installDirectory == install && !r.reset);
    CHECK(exists(join(root, ProfileRoot::kMarkerFileName)));
    CHECK(exists(join(root, "swgemu.cfg")) && exists(join(root, "options.cfg")));
    CHECK(readFile(join(root, "options.cfg")) == "[ClientGame]\r\n\tskipIntro=1\r\n");
    CHECK(exists(join(root, "swgemu_machineoptions.iff")) && exists(join(root, "dpvs.dll")));
    CHECK(exists(join(root, "string\\en\\live_motd.stf")) && exists(join(root, "texture\\loading\\space\\images\\load.dds")) && exists(join(root, "miles\\mssmp3.asi")));
    CHECK(!exists(join(root, "data_static_mesh_00.tre")) && !exists(join(root, "SWGEmu.exe")));                    // archives and executables stay in the install
    CHECK(!exists(join(root, "profiles")) && !exists(join(root, "characterlist_trav.txt")) && !exists(join(root, "exitchain_debug.txt")));   // no profile, no character list
    CHECK(r.filesCopied == 7 && r.skippedLinks == 0);       // swgemu.cfg, options.cfg, swgemu_machineoptions.iff, dpvs.dll, live_motd.stf, load.dds, mssmp3.asi
    CHECK(exists(join(install, "profiles\\default_temporary\\281474993649994.opt")));      // the install is untouched

    // ---- the run writes into its root; the next launch starts clean ----
    writeFile(join(root, "profiles\\default_temporary\\1.opt"), "the profile of the first run");
    writeFile(join(root, "swgemu_machineoptions.iff"), "FORM-changed-by-the-first-run");
    writeFile(join(root, "leftover.txt"), "x");
    CHECK(readFile(join(install, "swgemu_machineoptions.iff")) == "FORM-machine-options");   // the copy was written, not the install's file
    r = ProfileRoot::prepare(install, root);
    CHECK(r.ok && r.reset);
    CHECK(!exists(join(root, "profiles")) && !exists(join(root, "leftover.txt")));
    CHECK(readFile(join(root, "swgemu_machineoptions.iff")) == "FORM-machine-options");     // seeded again from the install
    CHECK(exists(join(root, ProfileRoot::kMarkerFileName)));

    // ---- refusals: nothing is deleted ----
    const std::string foreign = join(base, "foreign");
    writeFile(join(foreign, "precious.txt"), "do not delete");
    r = ProfileRoot::prepare(install, foreign);                                              // not empty, no marker
    CHECK(!r.ok && !r.error.empty());
    CHECK(readFile(join(foreign, "precious.txt")) == "do not delete");
    CHECK(!ProfileRoot::prepare(install, install).ok);                                       // the install itself
    CHECK(!ProfileRoot::prepare(install, join(install, "run")).ok);                          // inside the install
    CHECK(!exists(join(install, "run")));
    makeDirectories(join(root, "inner"));
    CHECK(!ProfileRoot::prepare(join(root, "inner"), root).ok && exists(join(root, "inner")));   // the install inside the root would be emptied with it
    CHECK(!ProfileRoot::prepare(install, "C:\\").ok);                                        // a drive root
    CHECK(!ProfileRoot::prepare(join(base, "no_such_install"), join(base, "run2")).ok);      // no install
    CHECK(!exists(join(base, "run2")));
    CHECK(!ProfileRoot::prepare("", root).ok && !ProfileRoot::prepare(install, "").ok);
    writeFile(join(base, "a_file"), "x");
    CHECK(!ProfileRoot::prepare(install, join(base, "a_file")).ok);                          // the root is a file
    // an empty existing directory is fine
    const std::string empty = join(base, "empty");
    makeDirectories(empty);
    CHECK(ProfileRoot::prepare(install, empty).ok);

    // ---- removeTreeNoFollow ----
    CHECK(ProfileRoot::removeTreeNoFollow(join(base, "does_not_exist")));
    writeFile(join(base, "tree\\a\\b\\c.txt"), "x");
    SetFileAttributesA(join(base, "tree\\a\\b\\c.txt").c_str(), FILE_ATTRIBUTE_READONLY);    // a read-only file must not stop the removal
    CHECK(ProfileRoot::removeTreeNoFollow(join(base, "tree")) && !exists(join(base, "tree")));

    // ---- the automatic root of an automated run, its removal and the stale roots of failed runs ----
    {
        const std::string automatic = ProfileRoot::automaticRootPath();
        CHECK(ProfileRoot::isAbsolutePath(automatic));
        CHECK(automatic.find("\\swg_client_runs\\run_") != std::string::npos);
        CHECK(automatic.find("run_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId())) + "_") != std::string::npos);   // the process id makes it this run's

        const std::string runs = join(base, "runs");
        const std::string oldMarked = join(runs, "run_1_1");
        const std::string newMarked = join(runs, "run_2_2");
        const std::string unmarked = join(runs, "something_else");
        writeFile(join(oldMarked, ProfileRoot::kMarkerFileName), "marker");
        writeFile(join(oldMarked, "profiles\\x\\1.opt"), "x");
        writeFile(join(newMarked, ProfileRoot::kMarkerFileName), "marker");
        writeFile(join(unmarked, "precious.txt"), "do not delete");
        // age the first directory by two days: set its last write time
        {
            HANDLE h = CreateFileA(oldMarked.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            CHECK(h != INVALID_HANDLE_VALUE);
            if (h != INVALID_HANDLE_VALUE)
            {
                FILETIME now;
                GetSystemTimeAsFileTime(&now);
                ULARGE_INTEGER t;
                t.LowPart = now.dwLowDateTime;
                t.HighPart = now.dwHighDateTime;
                t.QuadPart -= 48ull * 3600ull * 10000000ull;
                FILETIME old;
                old.dwLowDateTime = t.LowPart;
                old.dwHighDateTime = t.HighPart;
                CHECK(SetFileTime(h, nullptr, nullptr, &old) != FALSE);
                CloseHandle(h);
            }
        }
        const std::string unmarkedOld = join(runs, "old_unmarked");
        writeFile(join(unmarkedOld, "precious.txt"), "do not delete");
        {
            HANDLE h = CreateFileA(unmarkedOld.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
            FILETIME old = {0, 0};
            GetSystemTimeAsFileTime(&old);
            ULARGE_INTEGER t;
            t.LowPart = old.dwLowDateTime;
            t.HighPart = old.dwHighDateTime;
            t.QuadPart -= 72ull * 3600ull * 10000000ull;
            old.dwLowDateTime = t.LowPart;
            old.dwHighDateTime = t.HighPart;
            if (h != INVALID_HANDLE_VALUE)
            {
                SetFileTime(h, nullptr, nullptr, &old);
                CloseHandle(h);
            }
        }
        CHECK(ProfileRoot::removeStaleRoots(runs, 24) == 1);
        CHECK(!exists(oldMarked));                      // marked and two days old: removed
        CHECK(exists(newMarked));                       // marked and new: kept (it may be a run that is still going)
        CHECK(exists(unmarked) && exists(unmarkedOld)); // not a profile root: never touched, however old
        CHECK(ProfileRoot::removeStaleRoots(join(base, "no_such_parent"), 24) == 0);

        // finishRun: an automatic root goes after exit code 0 only, and the working directory is left first
        const std::string run = join(base, "automatic_run");
        CHECK(ProfileRoot::prepare(install, run).ok);
        char saved[MAX_PATH];
        GetCurrentDirectoryA(MAX_PATH, saved);
        SetCurrentDirectoryA(run.c_str());
        ProfileRoot::setActiveRoot(run);
        ProfileRoot::removeRootWhenDone(run);
        ProfileRoot::finishRun(7);
        CHECK(exists(run) && !ProfileRoot::activeRoot().empty());        // a failed run keeps its root
        ProfileRoot::finishRun(0);
        CHECK(!exists(run) && ProfileRoot::activeRoot().empty());         // a successful one removes it, although it was the working directory
        ProfileRoot::finishRun(0);                                        // nothing left to do: harmless

        // a successful run whose process still has a file of the root open (a loaded DLL): the root stays with both markers, minus what could go, and the sweeper removes it once
        // the process named in the directory is gone and the file is free.  999999 is not a process id (they are multiples of 4)
        const std::string runs2 = join(base, "runs2");
        const std::string locked = join(runs2, "run_999999_5");
        CHECK(ProfileRoot::prepare(install, locked).ok);
        HANDLE const hold = CreateFileA(join(locked, "dpvs.dll").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);   // no sharing: nobody can delete it
        CHECK(hold != INVALID_HANDLE_VALUE);
        SetCurrentDirectoryA(locked.c_str());
        ProfileRoot::setActiveRoot(locked);
        ProfileRoot::removeRootWhenDone(locked);
        ProfileRoot::finishRun(0);
        CHECK(exists(locked) && exists(join(locked, ProfileRoot::kMarkerFileName)) && exists(join(locked, ProfileRoot::kDoneMarkerFileName)));
        CHECK(exists(join(locked, "dpvs.dll")) && !exists(join(locked, "swgemu.cfg")) && !exists(join(locked, "string")));            // only the open file is left
        CHECK(ProfileRoot::removeStaleRoots(runs2, 24) == 0 && exists(locked));                                                         // still open: cannot be removed yet
        if (hold != INVALID_HANDLE_VALUE)
            CloseHandle(hold);
        CHECK(ProfileRoot::removeStaleRoots(runs2, 24) == 1 && !exists(locked));                                                        // free and its process is gone: removed
        // the done root of a process that is still running (this one) is left alone
        const std::string mine = join(runs2, "run_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId())) + "_6");
        CHECK(ProfileRoot::prepare(install, mine).ok);
        writeFile(join(mine, ProfileRoot::kDoneMarkerFileName), "done");
        CHECK(ProfileRoot::removeStaleRoots(runs2, 24) == 0 && exists(mine));
        // the root of a failed run (no done marker) stays, whether or not its process is gone, until it is old
        const std::string failedRun = join(runs2, "run_999999_7");
        CHECK(ProfileRoot::prepare(install, failedRun).ok);
        CHECK(ProfileRoot::removeStaleRoots(runs2, 24) == 0 && exists(failedRun));
        SetCurrentDirectoryA(saved);
    }

    // ---- the active root ----
    CHECK(ProfileRoot::activeRoot().empty());
    ProfileRoot::setActiveRoot(root);
    CHECK(ProfileRoot::activeRoot() == root);
    ProfileRoot::setActiveRoot("");

    // ---- the command line ----
    {
        char exe[] = "SwgClient_r.exe", a1[] = "--client", a2[] = "C:\\inst", a3[] = "--profile-root", a4[] = "relative\\dir", a5[] = "--smoke", a6[] = "30";
        char *argv[] = { exe, a1, a2, a3, a4, a5, a6 };
        CommandLine cl;
        CHECK(cl.parse(7, argv));
        CHECK(cl.clientDir == "C:\\inst" && cl.smoke && cl.smokeFrames == 30);
        CHECK(ProfileRoot::isAbsolutePath(cl.profileRoot));                                  // made absolute while the working directory is still the start directory
        CHECK(cl.profileRoot.size() > std::string("relative\\dir").size() && cl.profileRoot.compare(cl.profileRoot.size() - 12, 12, "relative\\dir") == 0);
    }
    {
        char exe[] = "SwgClient_r.exe", a1[] = "--profile-root";
        char *argv[] = { exe, a1 };
        CommandLine cl;
        CHECK(!cl.parse(2, argv) && !cl.error.empty());                                      // the value is required
    }
    {
        char exe[] = "SwgClient_r.exe", a1[] = "--smoke";
        char *argv[] = { exe, a1 };
        CommandLine cl;
        CHECK(cl.parse(2, argv) && cl.profileRoot.empty());                                  // no option, no root: the default behaviour is unchanged
    }

    ProfileRoot::removeTreeNoFollow(base);
    CHECK(!exists(base));
    std::printf("w22_02_profile_root_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
