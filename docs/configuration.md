# Configuration

This document describes what you have to provide to run the client and what you can set: the game
installation, the configuration files, the login server, the command line, the environment variables and
the setup program. How to build the client is described in [building.md](building.md).

## Contents

- [The game installation](#the-game-installation)
- [How the client finds the installation](#how-the-client-finds-the-installation)
- [What the client writes](#what-the-client-writes)
- [The configuration files](#the-configuration-files)
- [The keys you need](#the-keys-you-need)
- [The login server](#the-login-server)
- [The command line](#the-command-line)
- [Environment variables](#environment-variables)
- [The setup program](#the-setup-program)
- [The log and crash reports](#the-log-and-crash-reports)

## The game installation

This repository contains no game content. The client reads everything it shows and plays from a game
installation that you provide: a directory that holds the configuration file `swgemu.cfg` and the `.tre`
archives of the game.

The client uses these files of the installation:

| File | Purpose |
|------|---------|
| `swgemu.cfg` and the files it includes | The configuration. Without it the client stops. |
| The `.tre` archives named in the configuration | All game data. |
| Loose files under the directory | A file on disk is used before the same path in an archive. |
| `swgemu_machineoptions.iff`, `profiles\` | Options and profiles that the game saves. |
| `s207_r.dll` | The HLSL compiler of the original. Used only through the helper program `hlslHelper.exe`. |
| `SWGEmu_Setup.exe` | Optional. The build takes the icon of the setup program from it. |

An installation also holds `dpvs.dll` and `Mss32.dll`, 32-bit libraries that the original client loads, as
it loads `s207_r.dll`. The client of this branch is a 64-bit program and loads none of the three into its
process. It has its own visibility-culling library and audio back end. It compiles the HLSL vertex
programs with a 64-bit compiler DLL of the system, or, with `[ClientImprovements] hlslInProcess=0` or when no
such DLL loads, with the compiler of `s207_r.dll` in the helper program `hlslHelper.exe`. [x64.md](x64.md)
describes this, including where the files are looked for.

Do not copy files of the installation into the repository; see [contributing.md](contributing.md).

## How the client finds the installation

The client works in one directory, its working directory, and reads `swgemu.cfg` there. All relative paths
in the configuration are relative to it.

- `SwgClient_r.exe --client <dir>` makes `<dir>` the working directory.
- Without `--client` the client uses the directory it was started in.

The client does not look for an installation anywhere else. It reads no registry key and no environment
variable for this. When there is no `swgemu.cfg` in the working directory, it stops with exit code 3.

The script `scripts\build\Run-Client.ps1` passes `--client` for you. It takes the directory from its
parameter `-Client <dir>` or, without the parameter, from the environment variable `SWG_CLIENT_DIR`.

The programs themselves can be anywhere. The client loads its graphics plugin `recon_s207_r.dll` from the
directory of `SwgClient_r.exe`, so keep the two together. When the HLSL helper is used (see above), keep
`hlslHelper.exe` there as well, or name it with `SWG_HLSL_HELPER_EXE`. The Vulkan renderer is the folder
`dxvk` beside `SwgClient_r.exe` (see [renderer.md](renderer.md)); keep it there too. Two ways to start the
client by hand:

    build\x64-release\bin\SwgClient_r.exe --client "C:\path\to\installation"

or copy `SwgClient_r.exe`, `recon_s207_r.dll`, the folder `dxvk` and, when the helper is used,
`hlslHelper.exe` into your copy of the installation and start `SwgClient_r.exe` there.

## What the client writes

The client writes into its working directory, which is the installation:

- `profiles\<account>\<galaxy>\...`: the settings of an account and its characters, such as key bindings,
  window positions, macros and notes.
- `swgemu_machineoptions.iff`: the options of the machine that the options window of the game saves.
- `characterlist_<account>.txt`: the cached character list of an account.
- `ui.log`: messages of the user interface loader.

For this reason, **work on a copy of your installation**, not on the one you play with.

The log and the crash reports are written beside `SwgClient_r.exe`, wherever that file is (see
[The log and crash reports](#the-log-and-crash-reports)). The compiled vertex programs are kept in
`%LOCALAPPDATA%\SwgClientReconstructed\ShaderCache` (see `shaderCache` in
[improvements.md](improvements.md)).

To keep even these files out of the installation, start the client with `--profile-root <dir>`. The client
then copies the configuration files, the DLLs and the subdirectories of the installation, but not the
archives and not `profiles\`, into `<dir>` and works there. The archives are still read from the
installation. Such a run starts without a profile, and its log is written into `<dir>` too. A directory
that an earlier run of this kind created is emptied first. Any other directory that is not empty is
refused.

## The configuration files

The format is the one of the original client:

    # a comment (a line can also start with ;)
    [ClientGraphics]
        screenWidth=1920
        windowed=1
    .include "options.cfg"

A line `[Section]` starts a section and `key=value` defines a key in it. `.include "file"` reads another
file at that point; the path is relative to the including file, and a file that does not exist is skipped.
A key can be defined more than once, and the last definition wins. Section and key names are not case
sensitive. Every key has a default in the code, so an absent key is never an error. The section
"Configuration files" of [architecture.md](architecture.md) has the details.

The client loads, in this order:

1. `swgemu.cfg` in the working directory, with every file it includes.
2. The values of the environment variables `SWG_CLIENT_IMPROVEMENTS` and `SWG_CLIENT_FRAME_RATE_LIMIT`, when
   they are set (see [Environment variables](#environment-variables)).
3. Every `-s <Section> <key=value>` of the command line.

Because the last definition wins, the command line overrides the files.

`options.cfg` is the file that the setup program writes (see [The setup program](#the-setup-program)). The
client reads it only when `swgemu.cfg` includes it. The setup program rewrites the whole file each time it
saves, so put keys of your own into `swgemu.cfg` or into another included file, after the line that
includes `options.cfg` if they are to override it.

The log lists every included file that was not found (`Config: missing include ...`), and every override
of the command line.

## The keys you need

These are the keys that decide whether the client starts and where it connects. Check them in the
configuration of your installation. The archive names and the server name in the example are placeholders.

    [SharedFile]
        searchTree_00_0=first_archive.tre
        searchTree_00_1=second_archive.tre

    [ClientGraphics]
        rasterMajor=7
        screenWidth=1280
        screenHeight=720
        windowed=1

    [ClientGame]
        loginServerAddress0=login.example.org
        loginServerPort0=44453

| Section and key | Default | Meaning |
|-----------------|---------|---------|
| `[SharedFile] searchTree_<n>_<priority>` | none | A `.tre` archive to mount. See below. |
| `[ClientGraphics] rasterMajor` | `5` | Selects the graphics plugin. It must be `7`. |
| `[ClientGraphics] screenWidth`, `screenHeight` | `1024`, `768` | The size of the picture in pixels. |
| `[ClientGraphics] windowed` | `0` | `1` runs in a window, `0` full screen. |
| `[ClientGraphics] borderlessWindow` | `0` | `1` gives the window no title bar and no frame. |
| `[ClientGame] loginServerAddress`, `loginServerPort` | `localhost`, `44453` | The login server. |
| `[ClientAudio] audioBackEnd` | `replacement` | `miles` or `replacement`. See [x64.md](x64.md). |
| `[ClientAudio] disableMiles` | `0` | `1` runs the client without sound. |
| `[ClientImprovements] ...` | on | The improvements. See [improvements.md](improvements.md). |
| `[ClientImprovements] renderer` | absent | `d3d9` or `vulkan`. See [renderer.md](renderer.md). |

**Archives.** Each `searchTree_<n>_<priority>` key names one archive; `<n>` and `<priority>` are numbers.
A relative path is relative to the working directory. When a file exists in more than one archive, the
archive with the higher priority number is used. An archive that cannot be opened is skipped and named in
the log (`FileSystem: not mounted: ...`). The client stops with exit code 4 when no archive could be
mounted, or when it cannot read the file `appearance/defaultappearance.msh` through the archives, which it
tries as a check.

**The graphics plugin.** The client builds the name of the plugin from `rasterMajor` and loads
`recon_s2<NN>_r.dll`. This repository builds one plugin, `recon_s207_r.dll`, so the key has to be `7`. With
another value, or without the key, the plugin is not found and the client stops with exit code 6.

**Screen size.** `screenWidth`, `screenHeight` and `windowed` are also read from the section
`[SharedFoundation]`; a value in `[ClientGraphics]` takes precedence.

The client reads many more keys, most of them with the names and defaults of the original client. A key
is read by a class named `Config<Library>` in the library that uses it, for example `ConfigClientGraphics`
in `src/client/graphics/core/clientGraphics`. To find the reader of a key, search the sources for its name:

    git grep -n "\"borderlessWindow\"" src

## The login server

The client connects to a login server first. The address comes from the section `[ClientGame]`:

- **A numbered list.** `loginServerAddress0` and `loginServerPort0`, then `loginServerAddress1` and
  `loginServerPort1`, and so on. The list ends at the first number that has no address key. An entry
  without a port, or with port 0, is ignored. When the list has more than one entry, the client picks one
  at random for each login.
- **A single server.** When there is no numbered list, the client uses `loginServerAddress` and
  `loginServerPort`. Their defaults are `localhost` and `44453`.

You type the account name and the password into the login page. Two more keys of `[ClientGame]` affect
that page: `loginClientID` fills in the account name, and `autoConnectToLoginServer=1` presses the button
once when the page first opens.

The galaxies, and the addresses of their servers, come from the login server. They are not configured in
the client.

A server address can be given for one run on the command line:

    SwgClient_r.exe --client <dir> -s ClientGame loginServerAddress0=192.0.2.10
                    -s ClientGame loginServerPort0=44453

(Type it on one line.)

The client does not write the value of an override to the log when the key contains `password` or
`loginClientID`.

## The command line

    SwgClient_r.exe [--client <dir>] [-s <Section> <key=value>]... [options]

The options for normal use:

| Option | Meaning |
|--------|---------|
| `--client <dir>` | The game installation. The client changes to this directory first. |
| `-s <Section> <key=value>` | Sets one configuration key for this run. It can be given more than once. |
| `--log-file <path>` | The log file. The default is `SwgClient_recon.log` beside the executable. |
| `--profile-root <dir>` | Work in a private copy of the installation's small files (see above). |
| `--frame-rate-limit <n>` | Frames a second, at most 1000; `0` for no limit; `original` for 30. |
| `--cui-no-splash` | Start at the login page, without the splash screen. |
| `--no-input` | Do not open the DirectInput devices. |

`--frame-rate-limit` overrides the key `frameRateLimit` of [improvements.md](improvements.md).

The client has further options that exist for tests and for debugging. They run a fixed number of frames
and exit (`--smoke [frames]`), show a debug scene with a free camera (`--debug-scene`), or run a scene
without a server (`--world-replay <file>`, `--space-flight <zone>`, both with `--screenshot <png>`). The
header `src/game/client/application/SwgClient/CommandLine.h` lists every option.

`--smoke` and the scenes without a server are automated modes. In them the client opens no message boxes,
opens no real input devices and runs in a window. When the installation was given with `--client`, such a
run works in a private directory like the one of `--profile-root`, which it creates under the temporary
directory and removes after a run that ends with exit code 0.

An argument that the client does not know is ignored and named in the log. A malformed option ends the
client with exit code 2.

## Environment variables

### Read by the client

| Variable | Meaning |
|----------|---------|
| `SWG_HLSL_INPROCESS` | `0`: compile the HLSL programs with the helper, when the configuration does not set `[ClientImprovements] hlslInProcess`. |
| `SWG_HLSL_INPROCESS_DLL` | The 64-bit HLSL compiler DLLs to try, separated by `;`. Default: `D3DCompiler_47.dll`. |
| `SWG_HLSL_HELPER_EXE` | The path of `hlslHelper.exe`, when the helper is used. Default: beside `SwgClient_r.exe`. |
| `SWG_HLSL_COMPILER_DLL` | The path of `s207_r.dll`, when the helper is used. See [x64.md](x64.md) for the default. |
| `SWG_DXVK_DLL` | The path of the DXVK library. Default: `dxvk\d3d9.dll` beside the client. |
| `SWG_SHADER_CACHE_DIR` | The directory of the shader cache, instead of the one under `%LOCALAPPDATA%`. |
| `SWGCLIENT_MEMORY_SIZE_MB` | The limit of the client's memory manager in megabytes (digits only). |
| `SWG_CLIENT_IMPROVEMENTS` | `0` or `1`: sets `[ClientImprovements] enabled`. |
| `SWG_CLIENT_FRAME_RATE_LIMIT` | A number or `auto`: sets `[ClientImprovements] frameRateLimit`. |

Without `SWGCLIENT_MEMORY_SIZE_MB` the limit is three quarters of the physical memory, but at least 250 and
at most 750 megabytes. It is a soft limit: the client uses it to decide when to release cached data and
for some detail settings.

`SWG_CLIENT_IMPROVEMENTS` and `SWG_CLIENT_FRAME_RATE_LIMIT` exist for test runs. A `-s ClientImprovements
...` option on the command line is applied later and wins.

`SWG_HLSL_INPROCESS` and `SWG_HLSL_INPROCESS_DLL` are read by the graphics plugin. A name in
`SWG_HLSL_INPROCESS_DLL` without a directory is looked for in the system directory of Windows only. See
`hlslInProcess` in [improvements.md](improvements.md#the-hlsl-compiler).

The client does not read `SWG_CLIENT_DIR`. That variable is read by CMake, by
`scripts\build\Run-Client.ps1`, by the tool `terrain_heightmap` and by tests.

### For tests and diagnostics

These are not needed to play.

| Variable | Meaning |
|----------|---------|
| `SWG_RECON_PROFILE_ROOT` | Automated modes: the private directory of the run, or `none` for none. |
| `SWG_RECON_MACHINE_OPTIONS` | Automated modes: its machine options: a file, `defaults` or `install`. |
| `SWG_RECON_PLUGIN_RENDERER` | The renderer of other programs that load the plugin; see below. |
| `SWG_PERF_PROBE_SECONDS` | Seconds between the `[perf]` lines of the log. Default 60; `0` turns them off. |
| `SWG_STUTTER_MS` | A frame of this many milliseconds or more logs a `[stutter]` line. Default 100. |
| `SWG_X87_PC53` | `1`: the client keeps the floating point precision the process starts with. |

`SWG_RECON_PLUGIN_RENDERER` is explained in [renderer.md](renderer.md).

The sources read more variables, most of them with names that start with `SWG_`. They switch on
measurements and scripted test runs and write their results to the log. To list them:

    git grep -nE "getenv|GetEnvironmentVariable" src

### Read by the build and the scripts

| Variable | Meaning |
|----------|---------|
| `SWG_CLIENT_DIR` | The game installation, for CMake and `Run-Client.ps1` ([building.md](building.md)). |
| `SWG_HLSL_HELPER_EXE` | A prebuilt `hlslHelper.exe`, for `Package.ps1`. |
| `SWG_SCCACHE_DIR`, `SWG_SCCACHE_SIZE` | The directory and the size limit of the compiler cache. |

`scripts\setup\Enter-DevEnv.ps1` sets `SWG_ROOT` and `SWG_BIN` itself. They are not meant to be set by hand.

## The setup program

`SwgClientSetup_r.exe` is an options editor. It shows the hardware of the machine and lets you choose the
screen size, windowed or full screen, the level of graphics detail, sound and input settings. It stores
the choices in `options.cfg`.

- **Start it in the installation.** The program reads and writes `options.cfg` in the current directory.
  Start it without arguments, with the game installation as the current directory:

      cd "C:\path\to\installation"
      C:\path\to\build\x64-release\bin\SwgClientSetup_r.exe

- **The file is generated.** The program writes the whole file again each time, starting with the line
  `# options.cfg - Please do not edit this auto-generated file.` Keys that you add to it by hand are lost.
- **The client must include it.** `options.cfg` has an effect only when `swgemu.cfg` contains
  `.include "options.cfg"`.
- **What it writes.** Keys in the sections `[ClientAudio]`, `[ClientDirectInput]`, `[ClientGame]`,
  `[ClientGraphics]`, `[ClientObject/DetailAppearanceTemplate]`, `[ClientSkeletalAnimation]`,
  `[ClientTerrain]`, `[ClientTextureRenderer]`, `[ClientUserInterface]`, `[Direct3d9]`, `[SharedFile]`,
  `[SharedUtility]` and `[SharedGame]`, and in `[ClientImprovements]` the renderer and the visual
  upgrades. The other keys of `[ClientImprovements]` that the file has are kept and written back. Most keys
  are written only when the option differs from its default. The function `Options::save` in
  `src/game/client/application/SwgClientSetup/Options.cpp` is the complete list.
- **`rasterMajor`.** The program always writes `[ClientGraphics] rasterMajor`. It writes `7` in the normal
  case. It writes `5` when the option for the safe renderer is on, and `6` when the graphics card reports
  no pixel shaders or the shader version is set to none. The client of this repository has only the plugin
  for `7` (see [The keys you need](#the-keys-you-need)), so it does not start with those two settings.
- **The renderer choice.** The program has the choice between Direct3D 9 and Vulkan (DXVK) on its
  Graphics page. See [renderer.md](renderer.md).
- **The Visual quality page.** The tab after Graphics sets the [interface scale](improvements.md#interface-scale),
  anisotropic filtering and the
  [visual upgrades](improvements.md#visual-upgrades): render scale and its filter, MSAA, SMAA, soft shadow
  edges and the HDR settings. The lists offer only values that the plugin accepts. An untouched page writes
  nothing. The HDR controls are greyed out when Direct3D 9 is chosen or DXVK cannot run on the machine,
  SMAA and the soft shadow edges when MSAA is 2x or more (the client refuses them then), and every control
  when `options.cfg` has `[ClientImprovements] enabled=0`. Changes take effect at the next start of the
  client.
- **Crash report files.** At every start the program looks in the current directory for crash report
  files of the client (`SwgClient_?.exe-*.*`). It appends a summary of them to `minidump.log` and deletes
  them. Nothing is sent anywhere: the mail transport of the original program is not implemented.
- **Registry.** The program keeps a few values of its own, such as "do not show this warning again", under
  `HKEY_CURRENT_USER\Software\Sony Online Entertainment\StarWarsGalaxies\SwgClient`.

When the program is started with arguments, it does not open the editor. As the original program does, it
checks the machine, saves `options.cfg` and starts `SwgClient_r.exe` from the current directory with the
same arguments. This needs `SwgClient_r.exe` and its plugin in the current directory, which must be the
installation. The program expects the arguments that the original game passes to it; when they are
missing, it first shows a warning and asks whether to continue.

The setup program is optional. You can write the keys into the configuration yourself.

## The log and crash reports

- **The log** is `SwgClient_recon.log` beside `SwgClient_r.exe`, or the file given with `--log-file`. The
  log of the run before is kept as `SwgClient_recon.log.previous`. When the client is started from a
  console, it also writes the log lines to that console.
- **What it contains.** The working directory, the configuration that was loaded and every override, the
  archives that were mounted, the graphics plugin and the device, the audio back end, the state of every
  improvement, and each step of the shutdown. A code path that is missing writes a line with
  `UNIMPLEMENTED`.
- **Crash reports.** When the client crashes, it writes a text report and a minidump (`.mdmp`) beside the
  log, and the log says so. The minidump contains memory of the process; do not publish it.
- **Exit codes.** The exit code of the client says at which step a start failed. The table is in the
  section "Start-up" of [architecture.md](architecture.md).

Before you pass a log on, read it and remove what you do not want to share, such as an account name or a
server address. [contributing.md](contributing.md) says what a problem report should contain.
