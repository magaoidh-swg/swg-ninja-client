# Building

This document explains how to install the tools, configure, build, test and package the client. How to
point the finished client at a game installation, and every setting it reads at run time, is described in
[configuration.md](configuration.md). The structure of the code is described in
[architecture.md](architecture.md).

Contents:

- [What is built](#what-is-built)
- [Prerequisites](#prerequisites)
- [Installing the toolchain](#installing-the-toolchain)
- [The build environment](#the-build-environment)
- [Configure](#configure)
- [Build](#build)
- [Test](#test)
- [Run](#run)
- [Package](#package)
- [The compiler cache](#the-compiler-cache)
- [Git worktrees](#git-worktrees)
- [Troubleshooting](#troubleshooting)

## What is built

The client is a 32-bit (x86) Windows program written in C++17. It is built with the Microsoft C++ compiler
(MSVC), CMake and Ninja. The top-level `CMakeLists.txt` stops with an error when the compiler is not MSVC or
when it does not produce 32-bit code. There is no build for another compiler, another operating system or
64 bit on this branch.

A build produces these files in `build\x86-release\bin` (or `build\x86-debug\bin`):

| File | What it is |
|------|------------|
| `SwgClient_r.exe` | The client. A `.pdb` file and a linker map are written in Release builds too. |
| `recon_s207_r.dll` | The Direct3D 9 graphics plugin. The client loads it by this name; it has to stay next to the executable. |
| `SwgClientSetup_r.exe` | The settings program (see [configuration.md](configuration.md#the-settings-program)). |
| `terrain_heightmap.exe` | A command line tool that computes terrain heights from the terrain files of a game installation. |
| `swg_setup_extract_icon.exe` | A build tool, used only when `SWG_CLIENT_DIR` is set (see [CMake options](#cmake-options)). |
| test executables | One or more per directory under `tests/`, when `SWG_BUILD_TESTS` is `ON`. |

The executable and the plugin link the C runtime statically, so they do not need the Visual C++
redistributable.

A game installation is not needed to build or to run the tests. It is needed to run the client.

## Prerequisites

- Windows on a 64-bit x86 machine. The tools that the install script downloads are 64-bit programs; the
  code they produce is 32 bit.
- PowerShell. All scripts are PowerShell scripts (`.ps1`).
- Internet access while the toolchain is installed.
- Python 3 on `PATH`, for one step only: the download of the portable MSVC. It is not needed when Visual
  Studio (or the Visual Studio Build Tools) with the C++ x86 tools is installed.
- Git is optional. The scripts use it only to find the main checkout from a git worktree
  (see [Git worktrees](#git-worktrees)).

No administrator rights are needed. Everything is installed into `tools\bin` inside the checkout, which
is ignored by git.

## Installing the toolchain

```powershell
powershell -ExecutionPolicy Bypass -File scripts\setup\Install-Toolchain.ps1
```

The script installs into `tools\bin`:

| Tool | Version | Directory |
|------|---------|-----------|
| CMake | 4.4.4 | `tools\bin\cmake` |
| Ninja | 1.13.2 | `tools\bin\ninja` |
| sccache (optional compiler cache) | 0.18.0 | `tools\bin\sccache` |
| MSVC x86 and x64 compilers with the Windows SDK, portable | whatever the download script selects | `tools\bin\msvc` |

Things to know about it:

- Every download is checked against a SHA-256 value that is written in the script. A file that does not
  match is deleted and the script stops.
- The script can be run again at any time. A tool that is already there is skipped.
- `-NoSccache` leaves sccache out. The build works without it.
- The portable MSVC is fetched by a third-party Python script (`portable-msvc.py`), which the install
  script downloads, checks against its SHA-256 value and runs. That script downloads the compiler and SDK
  packages from Microsoft. The install script passes `--accept-license` to it, so by running the install
  script you accept the licence terms of those Microsoft packages. Read `Install-Toolchain.ps1` before you
  run it if this matters to you.
- The MSVC step is skipped when `tools\bin\msvc\setup_x86.bat` exists. There is no switch to skip it
  otherwise. When Python 3 is not on `PATH`, the script stops at this step with an error; CMake, Ninja and
  sccache are installed by then.

### Using an installed Visual Studio instead

When `tools\bin\msvc\setup_x86.bat` does not exist, the build environment looks for a Visual Studio
installation with the component `Microsoft.VisualStudio.Component.VC.Tools.x86.x64` (through `vswhere.exe`)
and uses its x86 compiler. CMake and Ninja are still taken from `tools\bin` when they are there; otherwise
they must be on `PATH`. `CMakePresets.json` uses version 6 of the preset format, which CMake reads from
version 3.25 on.

### Checking the result

```powershell
powershell -ExecutionPolicy Bypass -File scripts\setup\Test-Environment.ps1
```

The script prints one line per tool with its version. `cl` (which must be the x86 compiler), `link`, `cmake`
and `ninja` are required; `git` and `sccache` are optional. The exit code is 1 when a required tool is
missing.

## The build environment

```powershell
. .\scripts\setup\Enter-DevEnv.ps1
```

`Enter-DevEnv.ps1` prepares the current PowerShell session: it loads the x86 MSVC environment, puts CMake
and Ninja on `PATH`, and sets the variables of the compiler cache. It has to be dot-sourced (note the
leading dot), because it changes the environment of the calling session. It prints
`Dev env ready (x86). Tools: <directory>` at the end.

You need it only for the direct `cmake` and `ctest` commands shown below. Every script in `scripts\build`
calls it itself.

The script sets two variables that other parts of the build read. You do not set them yourself:
`SWG_ROOT` is the root of the checkout, and `SWG_BIN` is the `tools\bin` directory in use.

## Configure

```powershell
scripts\build\Configure.ps1 [-Config Debug|Release] [-Clean] [-ClientDir <dir>] [-NoSccache]
```

| Parameter | Meaning |
|-----------|---------|
| `-Config` | `Release` (the default) or `Debug`. |
| `-Clean` | Removes the build directory first. |
| `-ClientDir <dir>` | Stores the directory of your game installation in the CMake cache variable `SWG_CLIENT_DIR`. The directory must exist. Without the parameter, the value that is already in the build directory is kept. |
| `-NoSccache` | Configures with `SWG_USE_SCCACHE=OFF`. Without the switch the script passes `SWG_USE_SCCACHE=ON`. |

`Build.ps1` configures before it builds, so you rarely call `Configure.ps1` by hand.

### Presets

`CMakePresets.json` defines two configurations. Each has a configure preset, a build preset and a test
preset of the same name.

| Preset | Build type | Build directory |
|--------|------------|-----------------|
| `x86-release` | `Release` | `build\x86-release` |
| `x86-debug` | `Debug` | `build\x86-debug` |

Both use the Ninja generator and set `SWG_BUILD_TESTS=ON`. The scripts map `-Config Release` to
`x86-release` and `-Config Debug` to `x86-debug`.

The direct form, after `Enter-DevEnv.ps1`:

```powershell
cmake --preset x86-release
cmake --preset x86-release -DSWG_CLIENT_DIR=C:/path/to/installation -DSWG_USE_SCCACHE=OFF
```

### CMake options

| Variable | Default | Meaning |
|----------|---------|---------|
| `SWG_BUILD_TESTS` | `ON` | Builds the tests and registers them with CTest. The presets set it to `ON` on every configure. |
| `SWG_USE_SCCACHE` | `ON` | Uses sccache as the compiler launcher when it is found in `tools/bin/sccache`, in `$SWG_BIN/sccache` or on `PATH`. When it is not found, the build compiles without a cache. `Configure.ps1` and `Build.ps1` set this variable on every configure. |
| `SWG_CLIENT_DIR` | the environment variable `SWG_CLIENT_DIR` at the first configure, otherwise empty | Directory of the game installation. Optional; the build does not need it. See below. |

`SWG_CLIENT_DIR` has two effects at build time, and only when it is set:

- `SwgClientSetup_r.exe` gets an application icon. The icon is extracted at build time from
  `SWGEmu_Setup.exe` in that directory and is written into the build directory. Without it the program is
  built without an icon, and CMake prints a status line that says so.
- `terrain_heightmap.exe` uses the directory as its default installation.

CMake prints a warning when the variable is set to something that is not a directory.

To build without the tests, use the direct commands. The scripts always configure with the preset, which
turns the tests on again.

```powershell
. .\scripts\setup\Enter-DevEnv.ps1
cmake --preset x86-release -DSWG_BUILD_TESTS=OFF
cmake --build --preset x86-release
```

Settings that are fixed in `CMakeLists.txt` and are not options: C++17 without compiler extensions, the
static C runtime (`/MT`, `/MTd`), and debug information embedded in the object files for Debug builds
(`/Z7`), which is what allows the compiler cache to work.

## Build

```powershell
scripts\build\Build.ps1 [-Config Debug|Release] [-Clean] [-ClientDir <dir>] [-NoSccache]
```

The script enters the build environment, starts the compiler cache server when sccache is installed (not
with `-NoSccache`), configures as `Configure.ps1` does with the same parameters, and builds every target of
the preset. At the end it prints the path of `SwgClient_r.exe`.

The direct form, after `Enter-DevEnv.ps1` and a configure:

```powershell
cmake --build --preset x86-release
cmake --build --preset x86-release --target SwgClient
```

The second command builds only the client and what it depends on, including the graphics plugin. The CMake
target names of the three programs are `SwgClient`, `recon_s207_r` and `SwgClientSetup`.

## Test

```powershell
scripts\build\Test.ps1 [-Config Debug|Release] [-Include <regex>] [-Exclude <regex>] [-Jobs N]
```

| Parameter | Meaning |
|-----------|---------|
| `-Config` | Which build directory to test. `Release` is the default. Build it first. |
| `-Include <regex>` | Runs only the tests whose name matches (`ctest -R`). |
| `-Exclude <regex>` | Leaves out the tests whose name matches (`ctest -E`). Can be combined with `-Include`. |
| `-Jobs N` | How many tests run at the same time (`ctest -j`). The default is 3; the range is 1 to 64. |

The exit code of the script is the exit code of `ctest`. Output of failing tests is shown
(`--output-on-failure`).

The direct forms, after `Enter-DevEnv.ps1`:

```powershell
ctest --preset x86-release
ctest --test-dir build\x86-release --output-on-failure -R "^math_"
```

The tests are ordinary executables under `tests/`, one directory per area, and each is registered with
CTest. They build their own input and need no server. A few run additional checks when the environment
variable `SWG_CLIENT_DIR` names a game installation and leave those checks out otherwise;
`environment_unit_test` and `music_unit_test` need an installation as a whole (the environment variable,
else `SWG_CLIENT_DIR` of the configure) and are reported as skipped without one. The comment at the top of
the `CMakeLists.txt` of a test directory says so where it applies.
[contributing.md](contributing.md) describes how a test is written.

## Run

```powershell
scripts\build\Run-Client.ps1 -Client <game installation directory> [-Config Debug|Release]
```

The script starts `SwgClient_r.exe` from the build directory against the installation, waits for it, prints
the client log and returns the exit code of the client. The installation, the remaining parameters of the
script, the command line of the client and its configuration files are described in
[configuration.md](configuration.md).

## Package

```powershell
scripts\build\Package.ps1 [-Config Release|Debug]
```

The script copies `SwgClient_r.exe`, `SwgClient_r.pdb`, `recon_s207_r.dll` and `recon_s207_r.pdb` from the
build directory to `out\package` and writes `out\SwgClient_recon_release.zip` (or `..._debug.zip`) with the
same four files. An existing `out\package` directory and an existing zip file are replaced. The settings
program is not part of the package. The package contains no game content; it is useful only together with
a game installation.

## The compiler cache

sccache is optional. When it is installed and `SWG_USE_SCCACHE` is `ON`, compiled object files are kept in
a cache directory and reused by later builds of the same checkout path.

| Setting | Default | Meaning |
|---------|---------|---------|
| environment variable `SWG_SCCACHE_DIR` | `%LOCALAPPDATA%\SwgClient\sccache` | The cache directory. The log of the cache server is written next to it, as `<directory>-server.log`. |
| environment variable `SWG_SCCACHE_SIZE` | `40G` | The size limit of the cache. sccache removes the least recently used entries above it. |

Set these variables before you start a build. The scripts start one cache server per machine, on port
4411, and all checkouts of this project share it. The server reads its settings once, when it starts, and
exits by itself after three hours without requests. After changing a setting, stop the server so that the
next build starts it again with the new values:

```powershell
scripts\setup\Start-SccacheServer.ps1 -Stop
```

Stop it only when no build is running; a build that is using the server fails when it goes away.

To build without the cache, pass `-NoSccache` to `Build.ps1` (or `-DSWG_USE_SCCACHE=OFF` to `cmake`). To
keep it from being installed at all, pass `-NoSccache` to `Install-Toolchain.ps1`. Because `Build.ps1` sets
`SWG_USE_SCCACHE` on every configure, a value that you set by hand with `cmake -D` is overwritten by the next
`Build.ps1`.

## Git worktrees

`tools\bin` is ignored by git, so a worktree created with `git worktree add` has none. `Enter-DevEnv.ps1`
handles this: when the checkout has no `tools\bin\cmake\bin`, it uses the `tools\bin` of the main checkout,
which it finds through git. Install the toolchain once, in the main checkout.

## Troubleshooting

These are the problems the scripts and the build detect, with the message you will see.

| Message | Cause and remedy |
|---------|------------------|
| `SHA-256 mismatch for <file>` (Install-Toolchain) | A download is incomplete or is not the expected file. The script has deleted it. Run the script again. |
| `Python 3 is not on PATH; the download of the portable MSVC needs it.` (Install-Toolchain) | Install Python 3 and run the script again, or install Visual Studio with the x86 C++ tools. |
| `No x86 MSVC found. Run scripts\setup\Install-Toolchain.ps1` (warning, Enter-DevEnv) | Neither the portable MSVC nor a suitable Visual Studio was found. |
| `cmake / ctest not found under <dir> or on PATH.` (warning, Enter-DevEnv) | The toolchain is not installed. In a git worktree, install it in the main checkout. |
| `FAIL  cl(x86) ... cl is not x86` (Test-Environment) | The compiler on `PATH` is not the 32-bit compiler. Start a new PowerShell session and let the scripts set up the environment. |
| `SwgPreCU requires MSVC (x86).` (CMake) | CMake found another compiler. Dot-source `Enter-DevEnv.ps1` first, or use the scripts. |
| `SwgPreCU must be built for x86 (32-bit), but the active compiler has 8-byte pointers.` (CMake) | CMake was run in a 64-bit compiler environment. Dot-source `Enter-DevEnv.ps1` in a new session and configure into a clean build directory (`Configure.ps1 -Clean`). |
| `-ClientDir: <dir> is not a directory` (Configure) | The directory given with `-ClientDir` does not exist. |
| `SWG_CLIENT_DIR is set to "<dir>", which is not a directory.` (CMake warning) | The cache variable or the environment variable `SWG_CLIENT_DIR` names a directory that does not exist. Correct it, or set it to an empty value. |
| `configure failed (<code>)` or `build failed (<code>)` (Configure, Build) | CMake or the compiler reported an error; it is printed above this line. |
| `<dir> missing; run scripts\build\Build.ps1 -Config <config>` (Test) | The build directory of that configuration does not exist yet. |
| `ctest is not on PATH` (Test) | As for `cmake / ctest not found` above. |
| `<exe> not found; run scripts\build\Build.ps1 -Config <config>` (Run-Client) | The client of that configuration is not built yet. |
| `No game installation given.` or `<dir> is not a game installation: it holds no swgemu.cfg.` (Run-Client) | See [configuration.md](configuration.md#the-game-installation). |
| `missing <file>; run Build.ps1 -Config <config>` (Package) | The build of that configuration is missing or incomplete. |
| `sccache: port 4411 is open but does not answer --show-stats` or `sccache: --start-server failed` | The cache server could not be used or started. `Build.ps1` prints this as a warning and goes on. If the build then fails in the compile steps, build with `-NoSccache`. |

If the client builds but does not start, see "When the client does not start" in
[configuration.md](configuration.md#when-the-client-does-not-start).
