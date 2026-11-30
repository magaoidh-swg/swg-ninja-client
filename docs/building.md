# Building

This document describes how to install the build tools, and how to configure, build, test, run and package
the client. The files that the client needs at run time and its configuration are described in
[configuration.md](configuration.md). The structure of the code is described in
[architecture.md](architecture.md).

The project builds on Windows with the Microsoft compiler (MSVC) only. The build system is CMake with
Ninja. PowerShell scripts in `scripts\setup` and `scripts\build` wrap the usual steps; you can also call
CMake yourself (see [Plain CMake](#plain-cmake)).

Run all commands in PowerShell, in the root directory of the repository.

## Contents

- [Prerequisites](#prerequisites)
- [Installing the toolchain](#installing-the-toolchain)
- [Presets and build directories](#presets-and-build-directories)
- [CMake options](#cmake-options)
- [Configure](#configure)
- [Build](#build)
- [The HLSL helper program](#the-hlsl-helper-program)
- [Run](#run)
- [Test](#test)
- [Package](#package)
- [The compiler cache](#the-compiler-cache)
- [Plain CMake](#plain-cmake)
- [Troubleshooting](#troubleshooting)

## Prerequisites

- Windows on a 64-bit PC. The tools that the toolchain script downloads are 64-bit programs.
- PowerShell 5.1 or later.
- MSVC with the Windows SDK, with the compiler for x64, and the one for x86 if you build the helper
  program. The code is C++17. The build also uses the assembler `ml64`, which is part of MSVC.
- CMake and Ninja. `CMakePresets.json` uses version 6 of the preset format, which CMake reads from release
  3.25 on.
- Python 3 on `PATH`, for two things: the download of the portable MSVC, and the tests that are Python
  scripts. The build itself does not need Python.
- An internet connection for the toolchain script.

You do not need a game installation to build or to run the tests. You need one to run the client.

## Installing the toolchain

    scripts\setup\Install-Toolchain.ps1 [-AcceptMsvcLicense] [-Sccache]

The script installs the tools into `tools\bin` and needs no administrator rights. `tools\bin` is not
tracked by git. The script can be run again at any time; it installs only what is missing. Every download
is checked against a SHA-256 value that the script contains.

| What | Installed | Where |
|------|-----------|-------|
| CMake 4.4.4 | Always. | `tools\bin\cmake` |
| Ninja 1.13.2 | Always. | `tools\bin\ninja` |
| MSVC and Windows SDK, portable, x86 and x64 | Only with `-AcceptMsvcLicense`. | `tools\bin\msvc` |
| A Python virtual environment | When Python 3 is on `PATH`. No packages are installed. | `tools\bin\venv` |
| sccache 0.18.0 | Only with `-Sccache`. | `tools\bin\sccache` |

`-AcceptMsvcLicense` downloads the compiler and the SDK and accepts the license terms of Microsoft Visual
Studio in your name. Read those terms first. For the download the script fetches a third-party Python
script, checks its SHA-256 value and runs it; that script gets the packages from Microsoft's servers.
Without the switch nothing of MSVC is downloaded, and the script prints a warning.

A Visual Studio installation with the "Desktop development with C++" tools works as well: the scripts find
it with `vswhere` when `tools\bin\msvc` does not exist. CMake and Ninja may also come from `PATH` instead
of `tools\bin`.

Check the result:

    scripts\setup\Test-Environment.ps1 -Arch x64

The script prints the version of every tool. `cl` for the given architecture, `link`, `cmake` and `ninja`
are required; `git`, `python` and `sccache` are optional. The exit code is 1 when a required tool is
missing. `-Arch` is `x64` (the default) or `x86`.

The build scripts enter the developer environment themselves. To use the tools by hand, dot-source the
script that does it:

    . .\scripts\setup\Enter-DevEnv.ps1 -Arch x64

It sets the MSVC environment variables for the architecture and puts CMake, Ninja and the Python
environment on `PATH` for the current PowerShell session. `-Arch` is `x64` (the default) or `x86`. You can
enter the other architecture later in the same session.

## Presets and build directories

`CMakePresets.json` defines four presets. Each one has its own build directory, so all four can exist side
by side.

| Preset | Architecture | Configuration | Build directory | What it builds |
|--------|--------------|---------------|-----------------|----------------|
| `x64-debug` | 64-bit | Debug | `build\x64-debug` | The client, the plugin, the setup program, the tests. |
| `x64-release` | 64-bit | Release | `build\x64-release` | The same. |
| `x86-debug` | 32-bit | Debug | `build\x86-debug` | The helper program `hlslHelper.exe` only. |
| `x86-release` | 32-bit | Release | `build\x86-release` | The same. |

A preset does not select the compiler. The compiler is the one of the developer environment that is active,
and the preset states which architecture it expects. When the two do not match, the configure step stops
with an error (see [Troubleshooting](#troubleshooting)).

The scripts take `-Arch x64|x86` and `-Config Debug|Release` and derive the preset from them. Their defaults
are `x64` and `Release`. On this branch the client and the tests are built for x64 only, and the x86
presets are there for the target `hlslHelper` (see [The HLSL helper program](#the-hlsl-helper-program)).
The 32-bit client is on the branch `original`. [x64.md](x64.md) describes the 64-bit client.

All programs and DLLs of a build go to `build\<preset>\bin`.

## CMake options

| Name | Default | Meaning |
|------|---------|---------|
| `SWG_BUILD_TESTS` | `ON` | Build the test programs and register them with CTest, and build `terrain_heightmap` with every build. The scripts set it to `OFF` unless they get `-WithTests`. |
| `SWG_USE_SCCACHE` | `ON` | Use sccache as the compiler launcher when one is found. |
| `SWG_VULKAN` | `ON` | Build the renderer choice Direct3D 9 / Vulkan (DXVK). |
| `SWG_CLIENT_DIR` | empty | The directory of a game installation. Optional; see below. |
| `SWG_PYTHON` | found | The Python interpreter of the tests that are scripts. |
| `SWG_ARCH` | from the preset | `x86` or `x64`. Derived from the compiler; do not set it by hand. |

`SWG_VULKAN` compiles no Vulkan code and needs no Vulkan SDK. It builds the code that can load DXVK at run
time, and the renderer choice of the setup program (see [renderer.md](renderer.md)).

`SWG_CLIENT_DIR` names the directory that holds `swgemu.cfg`. The build does not need it. CMake takes the
value from `-DSWG_CLIENT_DIR=<dir>`, or from the environment variable `SWG_CLIENT_DIR` while the build
directory has no value yet, and stores it in the build directory. When it is set:

- `SwgClientSetup_r.exe` gets its application icon, which the build extracts from `SWGEmu_Setup.exe` in
  that directory with the small build tool `swg_setup_extract_icon.exe`. Without it the program is built
  without an icon, and the tool is not built.
- The tool `terrain_heightmap` and the tests that can read game data use the directory as their default.
  Without it those tests skip the part that needs game data.

A directory without `swgemu.cfg` gives a warning, not an error.

`SWG_PYTHON` is found in this order: a value given with `-DSWG_PYTHON=<python.exe>`, `tools\bin\venv`, the
`venv` of the `tools\bin` directory that the developer environment uses, `python3` or `python` on `PATH`.
Without a Python the tests that are Python scripts are not registered.

## Configure

    scripts\build\Configure.ps1 [-Config Debug|Release] [-Arch x64|x86] [-Clean]
                                [-ClientDir <dir>] [-WithTests]

| Parameter | Meaning |
|-----------|---------|
| `-Config` | `Release` (the default) or `Debug`. |
| `-Arch` | `x64` (the default) or `x86` (for the helper program only). |
| `-Clean` | Delete the build directory first. |
| `-ClientDir <dir>` | The game installation (it must hold `swgemu.cfg`); passed on as `SWG_CLIENT_DIR`. |
| `-WithTests` | Configure the tests and `terrain_heightmap` too (`SWG_BUILD_TESTS=ON`). |
| `-NoTests` | The default (`SWG_BUILD_TESTS=OFF`): the programs only. Accepted so that older command lines work. |

Example:

    scripts\build\Configure.ps1 -Config Release -ClientDir "C:\path\to\installation"

Every configure sets `SWG_BUILD_TESTS`, so a later configure without `-WithTests` turns the tests off again.
The presets themselves set `SWG_BUILD_TESTS=ON` (see [Plain CMake](#plain-cmake)).

You rarely need this script on its own, because `Build.ps1` configures before it builds.

## Build

    scripts\build\Build.ps1 [-Config Debug|Release] [-Arch x64|x86] [-Clean] [-KeepGoing]
                            [-ClientDir <dir>] [-WithTests]

The script enters the developer environment, starts the sccache server when sccache is installed, runs
`Configure.ps1` with the same parameters, and builds every target of the preset. `-Clean`, `-ClientDir`,
`-WithTests` and `-NoTests` mean the same as for `Configure.ps1`: by default the build makes the programs a
player needs, and `-WithTests` adds the tests and `terrain_heightmap`. In the x86 preset only the target `hlslHelper` builds, so
`Build.ps1 -Arch x86` stops with a message that names `Build-HlslHelper.ps1` (see
[The HLSL helper program](#the-hlsl-helper-program)). `Test.ps1`, `Run-Client.ps1` and `Package.ps1` do
the same with `-Arch x86`.

With `-KeepGoing` Ninja builds everything that can be built and reports every failing step. The script then
prints `BUILD FINISHED WITH ERRORS (exit code N)` and does not fail.

Examples:

    scripts\build\Build.ps1 -Config Release              # client only
    scripts\build\Build.ps1 -Config Release -WithTests   # client, tests and terrain_heightmap
    scripts\build\Build-HlslHelper.ps1 -Config Release   # the 32-bit helper program

What a build produces in `build\<preset>\bin`:

| File | What it is |
|------|------------|
| `SwgClient_r.exe` | The game client. `SwgClient_r.pdb` and `SwgClient_r.map` are written beside it. |
| `recon_s207_r.dll` | The graphics plugin. The client loads it from its own directory. |
| `SwgClientSetup_r.exe` | The setup program: an options editor that writes `options.cfg`. |
| `hlslHelper.exe` | The 32-bit helper program (see below): built in an x86 tree, copied into an x64 tree. |
| `dxvk\d3d9.dll`, `dxvk\LICENSE.txt` | DXVK, the Vulkan renderer, copied from `third_party/dxvk` (x64 trees with `SWG_VULKAN=ON`). |
| `swg_setup_extract_icon.exe` | The build tool that extracts the setup program's icon. Only when `SWG_CLIENT_DIR` holds `SWGEmu_Setup.exe`. |
| `terrain_heightmap.exe` | A developer tool that computes the terrain height of a planet from a game installation. Only with `-WithTests` (`SWG_BUILD_TESTS=ON`), or on request: `cmake --build --preset <preset> --target terrain_heightmap` in the developer environment. |
| Test programs | Only with `-WithTests` (`SWG_BUILD_TESTS=ON`). |

The programs and the plugin link the C runtime statically. They need no Visual C++ redistributable.

Debug builds, and the client and plugin of Release builds, have `.pdb` files. Keep them with the binaries:
crash reports use them to name functions.

## The HLSL helper program

The game data contains vertex programs in HLSL source. The original compiles them with the compiler
inside `s207_r.dll`, a 32-bit library of the game installation, which the 64-bit client cannot load. By
default the client compiles them in its own process with `D3DCompiler_47.dll` of Windows
(`[ClientImprovements] hlslInProcess=1`, see [improvements.md](improvements.md#the-hlsl-compiler)), and
needs no helper. With `hlslInProcess=0`, or when no 64-bit compiler DLL can be loaded, it starts
`hlslHelper.exe`, a 32-bit program that loads `s207_r.dll` and compiles on request. [x64.md](x64.md)
explains both ways.

`hlslHelper.exe` is a 32-bit program, so only an x86 build tree produces it. Build it alone:

    scripts\build\Build-HlslHelper.ps1 [-Config Debug|Release]

The script configures the preset `x86-<config>` and builds the one target `hlslHelper`. It prints the path
of the result, `build\x86-<config>\bin\hlslHelper.exe`.

How the 64-bit client gets the helper:

- An x64 build copies the helper beside the 64-bit `SwgClient_r.exe` when an x86 build of it exists at that
  time.
- `scripts\build\Run-Client.ps1` looks beside the 64-bit executable, then in `build\x86-<config>\bin`,
  then in `build\x86-release\bin`, and tells the client where the helper is.
- The environment variable `SWG_HLSL_HELPER_EXE` names a helper at another place. The client and
  `Package.ps1` read it.
- When you start `SwgClient_r.exe` by hand and the helper is used, the helper must be beside it, or the
  variable must be set.

When the helper is used but cannot be found, the client can use only the vertex programs that its shader
cache already holds.

## Run

    scripts\build\Run-Client.ps1 -Client <dir> [-Config Debug|Release] [-Arch x64|x86] [-Prewarm]
                                 [-NoSplash] [-DebugScene] [-Smoke] [-Frames N] [-ClientArgs '<arguments>']

`-Client <dir>` names the game installation: the directory that holds `swgemu.cfg`. Without the parameter
the script uses the environment variable `SWG_CLIENT_DIR`. One of the two is required. The client writes
profiles and options into that directory, so use a copy of your installation.

The script starts `build\<arch>-<config>\bin\SwgClient_r.exe --client <dir>`, waits for it, prints the log
and returns the exit code of the client. The log is `build\<arch>-<config>\bin\SwgClient_recon.log`.

| Parameter | Meaning |
|-----------|---------|
| `-Prewarm` | First run `hlslHelper.exe --prewarm --client <dir>` (see below). |
| `-NoSplash` | Start at the login page, without the splash screen (`--cui-no-splash`). |
| `-DebugScene` | Run a debug scene with a free camera instead of the user interface (`--debug-scene`). |
| `-Smoke`, `-Frames N` | Run N frames (default 120) and exit (`--smoke N`). |
| `-ClientArgs '<arguments>'` | More arguments for the client, passed on as they are. |

`-Prewarm` compiles the HLSL vertex programs of the installation with the helper into the shader cache
before the client starts, so the client does not have to compile each one when it is first used. These
entries serve the helper only; the in-process compiler of the default does not use them (see
[improvements.md](improvements.md#the-hlsl-compiler)). `-ClientArgs` can carry a
configuration override, for example `-ClientArgs '-s ClientImprovements renderer=d3d9'`.

To start the client without the script, see [configuration.md](configuration.md). It also lists the command
line options of the client.

## Test

    scripts\build\Test.ps1 [-Config Debug|Release] [-Arch x64|x86] [-Name <regex>] [-Exclude <regex>]
                           [-Fast] [-Range '<start>,<end>'] [-Jobs N]

Build first with `-WithTests` and the same `-Config` and `-Arch`. A build directory without the tests stops
the script with a message that says so. The script runs `ctest` on the build directory and returns its exit
code. The tests are built for x64 only; `-Arch` keeps its default.

| Parameter | Meaning |
|-----------|---------|
| (none) | Run every test. |
| `-Name <regex>` | Run only the tests whose name matches (`ctest -R`), for example `-Name '^math_'`. |
| `-Exclude <regex>` | Leave out the tests whose name matches (`ctest -E`). |
| `-Fast` | Leave out the tests with the label `slow` (`ctest -LE slow`). At present no test has that label. |
| `-Range '<start>,<end>'` | Run the tests with these numbers (`ctest -I`), for example `-Range '1,300'`. |
| `-Jobs N` | Run N tests at the same time. The default is 3, the maximum 16. |

The parameters can be combined. `ctest --test-dir build\<preset> -N` lists the tests with their numbers. A
range with an open end, such as `-Range '301,'`, runs from that number to the last test.

Things to know about the tests:

- They are plain programs without a test framework. A test passes when its program returns 0.
  [contributing.md](contributing.md) describes how to add one.
- They need no file from outside the repository. A few can also read a game installation. They find it
  through the environment variable `SWG_CLIENT_DIR`, else through `SWG_CLIENT_DIR` of the configure, and
  skip that part when there is none. `environment_unit_test` and `music_unit_test` need an installation
  as a whole; without one CTest reports them as skipped.
- The tests that are Python scripts are registered only when a Python was found at configure time.
- No test starts the client, and no test loads DXVK.
- `tests/hlslHelper` holds two tests of the HLSL compilers. `w64c_03_protocol_test` checks the wire
  format of the helper and its client library against fake helpers. `hlsl_inprocess_unit_test` compiles a
  program written for the test with the `D3DCompiler_47.dll` of Windows, and skips when that DLL does not
  load. Neither needs a game installation.
- Passing tests show that the parts they cover behave as the tests expect. They do not show that the client
  as a whole behaves like the original.

## Package

    scripts\build\Package.ps1 [-Config Debug|Release] [-Arch x64|x86] [-HelperExe <path>] [-NoBuildHelper]
                              [-OutDir <dir>] [-NoZip]

The script copies the binaries of a finished build into a directory and makes a zip file of it. With the
default `-Arch x64` it packs `build\x64-<config>` into `out\package-x64` and
`out\SwgClient_recon_x64_<config>.zip`. `<config>` in the name of the zip file is `release` or `debug`.
With `-Arch x86` the script stops with a message: an x86 tree of this branch holds no client to pack.

The package contains `SwgClient_r.exe`, `SwgClient_r.pdb`, `recon_s207_r.dll`, `recon_s207_r.pdb`,
`SwgClientSetup_r.exe`, `hlslHelper.exe`, `PACKAGE-x64.txt` (a short text that says how to run the
package) and the folder `dxvk` with DXVK's `d3d9.dll` and `LICENSE.txt`. The script checks that this
`d3d9.dll` is the file in `third_party/dxvk`. A build with `SWG_VULKAN=OFF` has no `bin\dxvk`, and its
package has no `dxvk` folder.

The script takes the helper from the first of these places that has it: `-HelperExe <path>`, the
environment variable `SWG_HLSL_HELPER_EXE`, `build\x64-<config>\bin`, `build\x86-<config>\bin`,
`build\x86-release\bin`. When none has it, the script runs `Build-HlslHelper.ps1`, unless `-NoBuildHelper`
says to stop with an error instead.

`-OutDir <dir>` packs into another directory. `-NoZip` skips the zip file.

Before it packs, the script checks that the client, the plugin and the setup program are 64-bit files, and
that the helper is a 32-bit file. Before it zips, it checks the directory against a fixed list of the
files a package may contain (`scripts\build\PackageContents.ps1`). A package contains only binaries of this
build, plus DXVK's `d3d9.dll` and its licence in the folder `dxvk`, and nothing else: no game file, no
`s207_r.dll`, no Vulkan loader, no other DXVK library, and no `d3d9.dll` outside `dxvk`.

The same check can be run on any directory:

    scripts\build\Test-PackageContents.ps1 -Dir out\package-x64 -Arch x64
    scripts\build\Test-PackageContents.ps1 -SelfTest

The first form exits with 1 when the directory holds a file that does not belong in a package or lacks one
that does. `-SelfTest` checks the list itself.

## The compiler cache

sccache is optional. It stores the output of compiler runs and reuses it when the same file is compiled
again with the same options, so a later full rebuild has less to compile.

- `scripts\setup\Install-Toolchain.ps1 -Sccache` installs it into `tools\bin\sccache`.
- CMake uses it when it finds one: in `tools\bin\sccache`, in the `tools\bin` directory of the developer
  environment, or on `PATH`. `-DSWG_USE_SCCACHE=OFF` builds without it.
- `Build.ps1` starts the sccache server before it builds. `scripts\setup\Start-SccacheServer.ps1` does the
  same by hand; with `-Stop` it stops the server.
- One server serves every checkout of this repository on the machine. It listens on port 4411 of the local
  machine and exits after three hours without requests.

Two environment variables change its settings. Set them for the user account, not for one shell, so that
every build sees the same values:

| Variable | Default | Meaning |
|----------|---------|---------|
| `SWG_SCCACHE_DIR` | `%LOCALAPPDATA%\SwgClientBuild\sccache` | The cache directory. |
| `SWG_SCCACHE_SIZE` | `40G` | The size limit of the cache. |

The server writes errors to a log file beside the cache directory; its name is the name of the cache
directory followed by `-server.log`.

## Plain CMake

The scripts are a convenience. After entering the developer environment you can use CMake and CTest
directly:

    . .\scripts\setup\Enter-DevEnv.ps1 -Arch x64
    cmake --preset x64-release
    cmake --build --preset x64-release
    ctest --preset x64-release

Options go on the configure line:

    cmake --preset x64-release -DSWG_BUILD_TESTS=OFF -DSWG_CLIENT_DIR="C:/path/to/installation"

To build only the programs of the client:

    cmake --build --preset x64-release --target SwgClient recon_s207_r SwgClientSetup

The target `SwgClient` builds the plugin too, because the client depends on it. To build the helper, enter
the x86 environment and use the x86 preset:

    . .\scripts\setup\Enter-DevEnv.ps1 -Arch x86
    cmake --preset x86-release -DSWG_BUILD_TESTS=OFF
    cmake --build --preset x86-release --target hlslHelper

## Troubleshooting

These are the problems that the scripts and the CMake files detect, with the messages they print.

**`SwgPreCU requires MSVC (x86 or x64).`** CMake found another compiler. Enter the developer environment
first, or use the scripts, which do it themselves.

**`SWG_ARCH=x64 was requested (preset x64-...), but the active C++ compiler targets x86.`** (or the
reverse). The preset and the developer environment do not match. Enter the environment of the preset's
architecture, for example `. .\scripts\setup\Enter-DevEnv.ps1 -Arch x64`. A build directory that was
configured with the wrong compiler has to be configured again from scratch; use `-Clean`.

**`No x64 MSVC found.`** (a warning of `Enter-DevEnv.ps1`). Neither `tools\bin\msvc` nor a Visual Studio
installation with the C++ tools exists. Run `scripts\setup\Install-Toolchain.ps1 -AcceptMsvcLicense`, or
install Visual Studio with the C++ tools.

**`cmake / ctest not found under ... or on PATH.`** Run `scripts\setup\Install-Toolchain.ps1`, or install
CMake and Ninja.

**`SHA-256 mismatch for <file>`** (from `Install-Toolchain.ps1`). The downloaded file is not the one the
script expects. The script deletes it. Run the script again. If the message returns, the file on the server
has changed; this can happen for the script that downloads MSVC, which is fetched from an address without a
version. In that case use a Visual Studio installation.

**`The MSVC download needs a Python 3 on PATH (python.exe).`** Install Python 3, or use a Visual Studio
installation.

**`-ClientDir '<dir>' is not a game installation: there is no swgemu.cfg in it`** (from `Configure.ps1`
and `Build.ps1`), and the similar message of `Run-Client.ps1`. Name the directory that holds `swgemu.cfg`.

**`SWG_CLIENT_DIR is '<dir>', but that directory holds no swgemu.cfg.`** (a CMake warning). The value in
the build directory or in the environment variable is wrong. Pass the right directory with `-ClientDir`,
or correct or remove the environment variable and configure again with `-Clean`. The build continues
either way.

**`No game installation named`** (from `Run-Client.ps1`). Pass `-Client <dir>` or set the environment
variable `SWG_CLIENT_DIR`.

**`<file> not found; run scripts\build\Build.ps1 ...`** or **`<directory> missing; run ...`**. The build
directory of that `-Config` and `-Arch` does not exist yet. Build with the same two parameters first.

**`no hlslHelper.exe ...`** (a warning of `Run-Client.ps1`, an error of `Package.ps1 -NoBuildHelper`).
Run `scripts\build\Build-HlslHelper.ps1`. The client itself needs the helper only when it does not
compile in its own process (see [The HLSL helper program](#the-hlsl-helper-program)).

**`<file> is a I386 file, expected AMD64`** (from `Package.ps1`), or the reverse. The build directory holds
binaries of the other architecture. Build again with `-Clean`.

**`the package contains / lacks files it must not`**. The package directory does not match the list in
`scripts\build\PackageContents.ps1`. The message names every file.

**`sccache: port 4411 is open but does not answer --show-stats`**. Another program uses the port, or the
sccache server hangs. `Build.ps1` prints this as a warning and builds anyway. To build without sccache,
configure with `-DSWG_USE_SCCACHE=OFF`.

**The client stops at start.** The exit code of `SwgClient_r.exe` says at which step; the table is in the
section "Start-up" of [architecture.md](architecture.md). The log names the reason.
