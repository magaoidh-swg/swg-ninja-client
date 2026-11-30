// test-isolation
// ProfileRoot.h -- a private working directory for one client run ("--profile-root <dir>" or the environment variable SWG_RECON_PROFILE_ROOT).
//
// The original keeps everything a run writes next to the install: profiles/<account>/<cluster>/<id>.opt .uis .inp .ca .inv ... , swgemu_machineoptions.iff,
// characterlist_*.txt, exitchain_debug.txt, screenShots/.  Every client of every test (and of every worktree: the tests share the reference install) therefore
// shared one profile: a client that exited in the middle of the scripted keyboard (switches the input scheme to "mmo" and back and saves the option
// files each time) left the next client in the wrong input scheme, and two clients that started together read each other's half written files.
//
// With a profile root the client:
//   1. creates <dir> (parents too), or resets it when it carries the marker file ".swg-profile-root" of an earlier run (an unmarked non-empty directory is refused);
//   2. seeds it from the install directory: the top level *.cfg / *.iff / *.dll files (swgemu.cfg and its includes, swgemu_machineoptions.iff, dpvs.dll, Mss32.dll ...)
//      and every sub directory except profiles/ (string/, texture/, miles/ ...).  Archives (*.tre) and executables are NOT copied, nor are profiles/ and
//      characterlist_*.txt: the run starts without a profile;
//   3. makes <dir> its working directory, the log's directory (unless --log-file is given) and the loose-file root of the TreeFile.  Relative [SharedFile]
//      searchTree_* paths keep resolving against the INSTALL directory (resolveInstallPath).
// Which runs have one:
//   * --profile-root <dir> (or SWG_RECON_PROFILE_ROOT=<dir>, for runs the tests start): that directory, kept after the run for a look at what the run wrote;
//   * an AUTOMATED run (--smoke, --world-replay) of an install given with --client, when neither is given: a fresh <temp>\swg_client_runs\run_<pid>_<tick>, removed again when
//     the run ends with exit code 0 and kept (the log is in it) when it does not; the roots of failed runs older than a day are removed by the next run.
//     SWG_RECON_PROFILE_ROOT=none switches that default off (the install is the working directory as it always was);
//   * every other run, the player's included: none.  The install directory stays the working directory exactly as before.
//
// the machine options.  The player's Options window saves swgemu_machineoptions.iff into the install directory (the terrain level of detail threshold, shadows
// bloom, the far plane, the detail level biases ...); a player who changes them makes the automated runs render something else (for example
// 77 of 831 terrain chunks).  So the root of an AUTOMATED run never gets the install's machine options unless asked for (SeedOptions::MO_install is the seed, kept
// for prepare's old two argument form): an automated run's root gets
//   * --machine-options <file>, else the variable SWG_RECON_MACHINE_OPTIONS=<file>: a copy of that file (the tests point it at a frozen baseline, tests/CMakeLists.txt);
//   * "defaults" (either way) or nothing given: no file, every option keeps its registered default;
//   * "install": the install's own file (the behaviour, on request only).
// Interactive runs are unchanged: normally they have no root and read the install's file as the original does; one started with --profile-root keeps the seed
// (the install's file) unless --machine-options names another (ClientMain).  The variable is never read by an interactive run.
#ifndef SWG_SWGCLIENT_PROFILEROOT_H
#define SWG_SWGCLIENT_PROFILEROOT_H

#include <string>

namespace ProfileRoot
{
    extern const char *const kEnvironmentVariable;   // "SWG_RECON_PROFILE_ROOT": the root of tests that do not pass the command line option (the command line wins)
    extern const char *const kMarkerFileName;        // ".swg-profile-root"
    extern const char *const kDoneMarkerFileName;    // ".swg-profile-root-done": an automatic root of a run that ended with exit code 0 and could not be removed completely
    extern const char *const kMachineOptionsFileName;            // "swgemu_machineoptions.iff" (LocalMachineOptionManager)
    extern const char *const kMachineOptionsEnvironmentVariable; // "SWG_RECON_MACHINE_OPTIONS"

    // what the root's swgemu_machineoptions.iff is
    struct SeedOptions
    {
        enum MachineOptions { MO_install, MO_defaults, MO_file };
        MachineOptions machineOptions = MO_install;      // MO_install: the install's file (the seed)
        std::string machineOptionsFile;                   // MO_file: copied into the root under kMachineOptionsFileName (absolute or relative to the working directory)
    };
    // the value of --machine-options / SWG_RECON_MACHINE_OPTIONS: "defaults" (or empty) -> MO_defaults, "install" -> MO_install, anything else -> MO_file with that path
    SeedOptions machineOptionsFromValue(const std::string &value);

    struct Result
    {
        bool ok = false;
        std::string error;
        std::string root;                 // absolute, no trailing separator
        std::string installDirectory;     // absolute, no trailing separator
        bool reset = false;               // an earlier run's content was removed
        unsigned filesCopied = 0;
        unsigned directoriesCopied = 0;
        unsigned long long bytesCopied = 0;
        unsigned skippedLinks = 0;        // reparse points under the install are never followed or copied
        std::string machineOptions;       // where the root's machine options came from (for the log)
    };

    // _fullpath without a trailing separator (forward slashes become backslashes); empty input gives empty output
    std::string absolutePath(const std::string &path);
    bool isAbsolutePath(const std::string &path);
    // a path of the configuration: absolute paths stay, relative ones are taken relative to the install directory
    std::string resolveInstallPath(const std::string &installDirectory, const std::string &path);

    // steps 1 and 2 above.  Both directories are made absolute first.  Refuses (ok = false, error set; nothing is deleted): the root equals, contains or lies inside the
    // install directory, the root is a drive root, an existing root that is not a directory, an existing non-empty root without the marker file.
    Result prepare(const std::string &installDirectory, const std::string &rootDirectory);                              // SeedOptions() (MO_install)
    // the same with the machine options chosen by `seed` (an MO_file that does not exist is refused: ok = false)
    Result prepare(const std::string &installDirectory, const std::string &rootDirectory, const SeedOptions &seed);

    // remembers the root a client run is using (ClientMain after prepare); empty when the run has none
    void setActiveRoot(const std::string &root);
    const std::string &activeRoot();

    // the default root of an automated run: <temp directory>\swg_client_runs\run_<process id>_<tick count>
    std::string automaticRootPath();
    // removes the marked directories below <parent> that were last written more than <maxAgeHours> ago (the roots of runs that failed or were killed), and the ones that carry
    // the "done" marker once the process named in "run_<pid>_<tick>" is gone (what a successful run could not remove: the DLLs it had loaded); returns how many
    unsigned removeStaleRoots(const std::string &parent, unsigned maxAgeHours);
    // the run's root is removed by finishRun when the run ends with exit code 0 (an automatic root); finishRun leaves the root's directory as the working directory first
    void removeRootWhenDone(const std::string &root);
    void finishRun(int exitCode);

    // removes <path> with everything below it.  Reparse points (junctions, symbolic links) are NEVER followed: the link itself is removed and its target is left alone.
    // Used for the content of a marked profile root and by the self-test scratch directories.  Returns false when something could not be removed.
    bool removeTreeNoFollow(const std::string &path);
}

#endif
