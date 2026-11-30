// w25_05_profile_seed_test.cpp -- the machine options of a profile root (ProfileRoot::prepare with SeedOptions, src/game/client/application/SwgClient/ProfileRoot.h)
// and the --machine-options option of CommandLine.  This is test infrastructure of this client (not in the original).
//
// A fake install is built under %TEMP% with a "player's" swgemu_machineoptions.iff.  Expectations are hand-derived from ProfileRoot.h:
//   MO_defaults  the root has no swgemu_machineoptions.iff, everything else of the seed is there, the install's file is untouched
//   MO_file      the root's swgemu_machineoptions.iff is a byte copy of the named file (not of the install's); a missing file is refused before anything is seeded
//   MO_install   the seed (the install's file), also what the two argument prepare still does
//   a root that an MO_install run left behind is emptied by an MO_defaults run: no machine options survive from it
//   the values of --machine-options / SWG_RECON_MACHINE_OPTIONS: "defaults" / "" / "install" / a path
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

    FILETIME lastWrite(const std::string &path)
    {
        WIN32_FILE_ATTRIBUTE_DATA data = {};
        GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &data);
        return data.ftLastWriteTime;
    }
    bool sameTime(const FILETIME &a, const FILETIME &b) { return a.dwLowDateTime == b.dwLowDateTime && a.dwHighDateTime == b.dwHighDateTime; }

    const char *const kPlayersOptions = "FORM-the-players-machine-options (written by the Options window of a live session)";
    const char *const kBaseline = "FORM-the-frozen-baseline-of-the-tests";

    void buildInstall(const std::string &install)
    {
        writeFile(join(install, "swgemu.cfg"), ".include \"options.cfg\"\r\n");
        writeFile(join(install, "options.cfg"), "[ClientGame]\r\n\tskipIntro=1\r\n");
        writeFile(join(install, "swgemu_machineoptions.iff"), kPlayersOptions);
        writeFile(join(install, "other_options.iff"), "an iff that is not the machine options");
        writeFile(join(install, "dpvs.dll"), "not really a dll");
        writeFile(join(install, "data_static_mesh_00.tre"), "an archive");
        writeFile(join(install, "profiles\\trav\\chat_colors.iff"), "colours");
        writeFile(join(install, "string\\en\\live_motd.stf"), "a string table");
    }

    void commandLine()
    {
        {
            const char *argv[] = { "SwgClient_r.exe", "--client", "C:\\install", "--machine-options", "defaults", "--smoke", "5" };
            CommandLine cl;
            CHECK(cl.parse(7, const_cast<char **>(argv)));
            CHECK(cl.machineOptionsGiven && cl.machineOptions == "defaults");
        }
        {
            const char *argv[] = { "SwgClient_r.exe", "--machine-options", "install" };
            CommandLine cl;
            CHECK(cl.parse(3, const_cast<char **>(argv)));
            CHECK(cl.machineOptionsGiven && cl.machineOptions == "install");
        }
        {
            // a relative file is made absolute against the working directory of the launch (before --client changes it)
            const char *argv[] = { "SwgClient_r.exe", "--machine-options", "baseline\\options.iff" };
            CommandLine cl;
            CHECK(cl.parse(3, const_cast<char **>(argv)));
            CHECK(cl.machineOptionsGiven && ProfileRoot::isAbsolutePath(cl.machineOptions));
            CHECK(cl.machineOptions.size() > 20 && cl.machineOptions.compare(cl.machineOptions.size() - 20, 20, "baseline\\options.iff") == 0);
        }
        {
            const char *argv[] = { "SwgClient_r.exe", "--machine-options" };
            CommandLine cl;
            CHECK(!cl.parse(2, const_cast<char **>(argv)));
            CHECK(!cl.error.empty());
        }
        {
            const char *argv[] = { "SwgClient_r.exe", "--smoke" };
            CommandLine cl;
            CHECK(cl.parse(2, const_cast<char **>(argv)));
            CHECK(!cl.machineOptionsGiven && cl.machineOptions.empty());
        }
        // the values
        CHECK(ProfileRoot::machineOptionsFromValue("").machineOptions == ProfileRoot::SeedOptions::MO_defaults);
        CHECK(ProfileRoot::machineOptionsFromValue("defaults").machineOptions == ProfileRoot::SeedOptions::MO_defaults);
        CHECK(ProfileRoot::machineOptionsFromValue("DEFAULTS").machineOptions == ProfileRoot::SeedOptions::MO_defaults);
        CHECK(ProfileRoot::machineOptionsFromValue("install").machineOptions == ProfileRoot::SeedOptions::MO_install);
        const ProfileRoot::SeedOptions file = ProfileRoot::machineOptionsFromValue("C:\\baseline\\swgemu_machineoptions.iff");
        CHECK(file.machineOptions == ProfileRoot::SeedOptions::MO_file && file.machineOptionsFile == "C:\\baseline\\swgemu_machineoptions.iff");
        CHECK(std::string(ProfileRoot::kMachineOptionsFileName) == "swgemu_machineoptions.iff");
        CHECK(std::string(ProfileRoot::kMachineOptionsEnvironmentVariable) == "SWG_RECON_MACHINE_OPTIONS");
    }
}

int main()
{
    char temp[MAX_PATH];
    GetTempPathA(MAX_PATH, temp);
    const std::string base = ProfileRoot::absolutePath(std::string(temp) + "w25_05_profile_seed_" + std::to_string(static_cast<unsigned long>(GetCurrentProcessId())));
    ProfileRoot::removeTreeNoFollow(base);
    const std::string install = join(base, "install");
    const std::string root = join(base, "root");
    const std::string baseline = join(base, "baseline\\frozen_machineoptions.iff");
    buildInstall(install);
    writeFile(baseline, kBaseline);
    const std::string installOptions = join(install, "swgemu_machineoptions.iff");
    const FILETIME installTime = lastWrite(installOptions);

    commandLine();

    // MO_defaults: no machine options in the root, the rest of the seed as made it
    {
        ProfileRoot::SeedOptions seed;
        seed.machineOptions = ProfileRoot::SeedOptions::MO_defaults;
        const ProfileRoot::Result r = ProfileRoot::prepare(install, root, seed);
        CHECK(r.ok);
        CHECK(!exists(join(root, "swgemu_machineoptions.iff")));
        CHECK(exists(join(root, "swgemu.cfg")) && exists(join(root, "options.cfg")) && exists(join(root, "other_options.iff")) && exists(join(root, "dpvs.dll")));
        CHECK(exists(join(root, "string\\en\\live_motd.stf")));
        CHECK(!exists(join(root, "profiles")) && !exists(join(root, "data_static_mesh_00.tre")));
        CHECK(r.filesCopied == 5);       // swgemu.cfg, options.cfg, other_options.iff, dpvs.dll, live_motd.stf
        CHECK(r.machineOptions.find("defaults") != std::string::npos);
        CHECK(readFile(installOptions) == kPlayersOptions && sameTime(lastWrite(installOptions), installTime));
    }

    // MO_file: the root's machine options are a copy of the named file
    {
        const ProfileRoot::Result r = ProfileRoot::prepare(install, root, ProfileRoot::machineOptionsFromValue(baseline));
        CHECK(r.ok);
        CHECK(r.reset);                                                     // the root of the run above was emptied first
        CHECK(readFile(join(root, "swgemu_machineoptions.iff")) == kBaseline);
        CHECK(r.filesCopied == 6);
        CHECK(r.machineOptions.find("a copy of") != std::string::npos && r.machineOptions.find("frozen_machineoptions.iff") != std::string::npos);
        CHECK(readFile(installOptions) == kPlayersOptions && sameTime(lastWrite(installOptions), installTime));
        // the copy is the run's own: writing it leaves the baseline alone
        writeFile(join(root, "swgemu_machineoptions.iff"), "FORM-saved-by-the-run");
        CHECK(readFile(baseline) == kBaseline);
    }

    // MO_file with a file that does not exist: refused, nothing seeded (the marker of the root is still written first, as does)
    {
        const ProfileRoot::Result r = ProfileRoot::prepare(install, root, ProfileRoot::machineOptionsFromValue(join(base, "no_such_options.iff")));
        CHECK(!r.ok);
        CHECK(r.error.find("does not exist") != std::string::npos);
        CHECK(!exists(join(root, "swgemu_machineoptions.iff")));
        CHECK(!exists(join(root, "swgemu.cfg")));
        CHECK(readFile(installOptions) == kPlayersOptions);
    }

    // MO_install (on request) and the two argument form: the seed with the install's file
    {
        const ProfileRoot::Result r = ProfileRoot::prepare(install, root, ProfileRoot::machineOptionsFromValue("install"));
        CHECK(r.ok);
        CHECK(readFile(join(root, "swgemu_machineoptions.iff")) == kPlayersOptions);
        CHECK(r.filesCopied == 6);
        CHECK(r.machineOptions.find("install") != std::string::npos);
        const ProfileRoot::Result r2 = ProfileRoot::prepare(install, root);
        CHECK(r2.ok && readFile(join(root, "swgemu_machineoptions.iff")) == kPlayersOptions);
    }

    // an MO_defaults run after the MO_install one: the player's options do not survive in the root
    {
        const ProfileRoot::Result r = ProfileRoot::prepare(install, root, ProfileRoot::machineOptionsFromValue("defaults"));
        CHECK(r.ok && r.reset);
        CHECK(!exists(join(root, "swgemu_machineoptions.iff")));
    }

    // an install without machine options and MO_install: the result says so
    {
        DeleteFileA(installOptions.c_str());
        const ProfileRoot::Result r = ProfileRoot::prepare(install, root, ProfileRoot::machineOptionsFromValue("install"));
        CHECK(r.ok);
        CHECK(!exists(join(root, "swgemu_machineoptions.iff")));
        CHECK(r.machineOptions.find("none") != std::string::npos);
    }

    CHECK(ProfileRoot::removeTreeNoFollow(base));
    std::printf("w25_05_profile_seed_test: %d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
