# Configuration

This document lists everything you have to provide to run the client and everything you may set: the game
installation, the command line, the configuration files, the environment variables and the settings
program. How to build is described in [building.md](building.md).

The defaults quoted here are the defaults in the code. To check one, search the source for the key name;
[architecture.md](architecture.md#configuration-files) explains where the configuration is read.

Contents:

- [The game installation](#the-game-installation)
- [Starting the client](#starting-the-client)
- [What the client writes](#what-the-client-writes)
- [Configuration files](#configuration-files)
- [The login server](#the-login-server)
- [Graphics, window and sound](#graphics-window-and-sound)
- [Command line](#command-line)
- [The log and crash reports](#the-log-and-crash-reports)
- [When the client does not start](#when-the-client-does-not-start)
- [Environment variables](#environment-variables)
- [The settings program](#the-settings-program)

## The game installation

The repository contains no game content. To run the client you need your own installation of the Star
Wars Galaxies Pre-CU client, in the form that is used with SWGEmu: a directory whose main configuration
file is `swgemu.cfg`. The client reads the following from that directory.

| What | Needed | Notes |
|------|--------|-------|
| `swgemu.cfg` and the files it includes | yes | The client stops with exit code 3 when `swgemu.cfg` cannot be opened. |
| The `.tre` archives named by the `[SharedFile] searchTree_...` keys | yes | An archive that is missing is skipped and listed in the log. The client stops with exit code 4 when no archive could be opened, or when `appearance/defaultappearance.msh` cannot be read through them. |
| `dpvs.dll` | yes | The visibility library. It is loaded from the working directory. Without it the world cannot be drawn. |
| `Mss32.dll` | for sound | The Miles Sound System. The client uses a copy next to its own executable when there is one, otherwise it loads the file by name. When the file or one of its functions is missing, the client runs without sound. |
| `s207_r.dll` | for some shaders | The Direct3D 9 plugin of the original client. The client never uses it for drawing, but the plugin of this project loads it, on first need, for its shader compiler: vertex programs that are written in HLSL are compiled with it. It is accepted only when it is the expected build of that file. Without it such a program cannot be created and the plugin reports a fatal error. |
| `swgemu_machineoptions.iff`, `profiles\` | no | Saved options. The client creates them (see [What the client writes](#what-the-client-writes)). |

Use a copy of your installation while you develop, not the directory you play with. The client writes into
it, and the settings program rewrites `options.cfg` and deletes files there
(see [The settings program](#the-settings-program)).

## Starting the client

### With the script

```powershell
scripts\build\Run-Client.ps1 -Client <game installation directory>
```

| Parameter | Meaning |
|-----------|---------|
| `-Client <dir>` | The game installation. `-ClientDir` is another name for the same parameter. When it is left out, the environment variable `SWG_CLIENT_DIR` is used. One of the two is required, and the directory must contain `swgemu.cfg`. |
| `-Config Debug\|Release` | Which build to run. `Release` is the default. |
| `-NoSplash` | Starts at the login page, without the splash screen (`--cui-no-splash`). |
| `-DebugScene` | Starts a scene with a free camera and no user interface instead of the game (`--debug-scene`). |
| `-Smoke` and `-Frames N` | Starts the client, runs N frames (120 by default) and exits (`--smoke N`). This is an automated run: see [Automated runs](#automated-runs). |
| `-ClientArgs '<text>'` | Further command line arguments for the client, as one string, for example `-ClientArgs '-s ClientGraphics windowed=1'`. |

The script starts `build\x86-<config>\bin\SwgClient_r.exe` with `--client <dir>` and
`--log-file build\x86-<config>\bin\SwgClient_recon.log`, waits until the client exits, prints the log and
returns the exit code of the client.

### Directly

```powershell
build\x86-release\bin\SwgClient_r.exe --client C:\path\to\installation
```

The client makes the directory given with `--client` its working directory. Without `--client` it uses the
current directory. Every relative path after that (`swgemu.cfg`, the archives, `dpvs.dll`, `profiles\`) is
resolved against the working directory. `recon_s207_r.dll` has to be next to `SwgClient_r.exe`.

The client itself does not read the environment variable `SWG_CLIENT_DIR`. Only `Run-Client.ps1`, the
build (see [building.md](building.md#cmake-options)), `terrain_heightmap.exe` and a few tests read it.

## What the client writes

Like the original client, an ordinary run keeps what it saves in the working directory, which is the game
installation:

- `swgemu_machineoptions.iff`: the options of the options window that belong to the machine;
- `profiles\`: files that belong to an account or a character (interface settings, the input scheme and
  others);
- `characterlist_*.txt` and screenshots (`screenShot0001` and so on).

The log and the crash reports are not written there (see
[The log and crash reports](#the-log-and-crash-reports)).

To keep a run out of the installation, give it a private working directory:

```powershell
SwgClient_r.exe --client C:\path\to\installation --profile-root C:\path\to\empty\directory
```

With `--profile-root <dir>` the client creates the directory, copies the small top-level files of the
installation (`*.cfg`, `*.iff`, `*.dll`) and its sub-directories into it, but not the archives, not
executables and not `profiles\`, and uses it as the working directory and as the place of the log. The
archives are still read from the installation. The directory must be empty, or must be a directory that an
earlier run prepared (it then carries the marker file `.swg-profile-root` and is emptied first). It must
not be inside the installation. The full rules are in the header comment of
`src/game/client/application/SwgClient/ProfileRoot.h`.

## Configuration files

The client loads `swgemu.cfg` from the working directory. The format (sections, `key=value`, `.include`,
comments, repeated keys) is described in [architecture.md](architecture.md#configuration-files). The points
that matter for a user:

- `.include "file.cfg"` reads another file, relative to the including file. A missing include is not an
  error; the log names it (`Config: missing include ...`). In an installation, `swgemu.cfg` normally
  consists of such lines, and the settings are in the included files.
- When a key is defined more than once, the value that was defined last is the one most reads use. A file
  that is included later therefore overrides an earlier one.
- `options.cfg` is the file the settings program writes. It is included from `swgemu.cfg` and is rewritten
  completely each time the settings program saves, so do not edit it by hand.
- `-s <Section> <key=value>` on the command line adds one setting after the file has been read, so it wins
  over the files. Example: `-s ClientGraphics screenWidth=1280`. The option can be given several times.
- The client does not write any `.cfg` file.

The keys below are the ones a user normally has to know. The code reads many more; each library reads its
own keys in a `Config...` class, with the default next to the read.

| Section | Key | Default | Meaning |
|---------|-----|---------|---------|
| `SharedFile` | `searchTree_<sku>_<priority>` | none | One archive to mount, for example `searchTree_00_12=data_texture_00.tre`. The path is relative to the installation. When two archives contain the same file, the one with the higher priority number wins. Write the section name and the `searchTree_` prefix exactly in this spelling. |
| `ClientGame` | `loginServerAddress0`, `loginServerPort0`, then `...1`, `...2` | none | The list of login servers. See [The login server](#the-login-server). |
| `ClientGame` | `loginServerAddress`, `loginServerPort` | `localhost`, `44453` | The login server that is used when the numbered list is empty. |
| `ClientGame` | `loginClientID` | empty | The account name that is filled in on the login page. |
| `ClientGraphics` | `rasterMajor` | `5` | Selects the graphics plugin. It must be `7`. See [Graphics, window and sound](#graphics-window-and-sound). |
| `ClientGraphics` | `screenWidth`, `screenHeight` | `1024`, `768` | The size of the window or of the full-screen mode. |
| `ClientGraphics` | `windowed` | `false` | Runs in a window instead of full screen. |
| `ClientGraphics` | `borderlessWindow` | `false` | Uses a window without a border. |
| `ClientAudio` | `disableMiles` | `false` | Turns sound off. `Mss32.dll` is then not loaded. |
| `ClientUserInterface` | `splashTimeoutSeconds` | `5` | How long the splash screen stays. |
| `ClientGame` | `enableChatLogging` | `false` | Writes a chat log for the character under `profiles\`. |
| `Station` | `sessionId` | empty | A session id handed over by a launcher. When it is set, the login page logs in with it instead of asking for a password. |

Boolean values accept `true`, `yes`, `on`, `false`, `no`, `off` and numbers. Section and key names are
matched without regard to case, with the one exception noted for `searchTree_` above.

## The login server

The client plays on servers that are compatible with SWGEmu Core3. Which server it connects to is decided
by the configuration files of the installation, not by this project:

1. The login page reads the numbered keys `[ClientGame] loginServerAddress0` and `loginServerPort0`, then
   `loginServerAddress1` and `loginServerPort1`, and so on, until an address key is missing. An entry whose
   port is 0 or missing is left out.
2. When that list has entries, one of them is picked at random for each login.
3. When the list is empty, `[ClientGame] loginServerAddress` and `loginServerPort` are used. Their defaults
   are `localhost` and port 44453.

To point the client at a server, set these keys in the configuration file of your installation that already
contains them (search the `.cfg` files for `loginServerAddress`), or override them for one run:

```powershell
scripts\build\Run-Client.ps1 -Client <dir> `
    -ClientArgs '-s ClientGame loginServerAddress0=192.0.2.10 -s ClientGame loginServerPort0=44453'
```

The address `192.0.2.10` is a placeholder. The account name and the password are typed into the login page.
The address of the connection server of a galaxy comes from the login server, not from the configuration.

A value given with `-s` is written to the log, except when the key contains `password` or `loginClientID`;
those values are logged as `<redacted>`.

## Graphics, window and sound

- **`rasterMajor` must be 7.** The client forms the name of its graphics plugin from this key
  (`recon_s2<NN>_r.dll`), and the only plugin that is built is `recon_s207_r.dll`. With another value the
  plugin file is not found and the client stops with exit code 6. The default in the code is 5, so the key
  has to be set: in `options.cfg` (see [The settings program](#the-settings-program)) or with
  `-s ClientGraphics rasterMajor=7`.
- The plugin uses Direct3D 9 with vertex and pixel shaders.
- `screenWidth`, `screenHeight` and `windowed` are read from `[ClientGraphics]`; when a key is missing
  there, the same key in `[SharedFoundation]` is used.
- Sound needs `Mss32.dll` (see [The game installation](#the-game-installation)). The log line
  `ClientAudio: Miles bound from ...` or `ClientAudio: Miles not available ...` tells what happened.
- An interactive run is limited to 30 frames a second, as in the original client. `--frame-rate-limit`
  changes that (see below).
- Most graphics and sound options are changed in the options window of the game and are saved in
  `swgemu_machineoptions.iff`, not in a `.cfg` file.

## Command line

The complete list, with the options that exist only for tests, is the comment at the top of
`src/game/client/application/SwgClient/CommandLine.h`. The options for normal use are:

| Option | Meaning |
|--------|---------|
| `--client <dir>` | The game installation. The client changes into this directory before it reads `swgemu.cfg`. |
| `-s <Section> <key=value>` | One configuration setting that wins over the files. May be repeated. |
| `--log-file <path>` | The log file. Crash reports are written next to it. |
| `--profile-root <dir>` | A private working directory for this run (see [What the client writes](#what-the-client-writes)). |
| `--cui-no-splash` | Starts at the login page, without the splash screen. |
| `--no-input` | Does not install DirectInput. No keyboard, mouse or joystick device is opened. |
| `--frame-rate-limit <n>` | The frame rate limit in frames a second, `0` for none, or `original` for the 30 of the original client. |
| `--debug-scene` | A scene with a free camera and no user interface, instead of the game. |
| `--smoke [frames]` | Starts, runs the given number of frames (120 by default) and exits with code 0. |

Without any option the client shows the splash screen, the login page, the list of galaxies, the character
selection and then the world.

An argument the client does not know is ignored and named in the log. A malformed command line ends the
client with exit code 2.

### Automated runs

`--smoke`, `--world-replay`, `--space-flight` and `--crash-test` are automated modes. They exist for tests
and behave differently from a normal run on purpose:

- no message boxes; errors go to the log and to `stderr`;
- no real input devices; the window is not activated, and the mouse cursor and the clipboard are left alone;
- the window is forced to windowed mode, 1280 x 720 unless a size is given with `-s`;
- no frame rate limit unless `--frame-rate-limit` is given;
- when the installation is given with `--client`, the run gets a private working directory of its own under
  `%TEMP%\swg_client_runs`, which is removed again after a run that ends with exit code 0. The run does not
  read the saved machine options of the installation; `--machine-options <file|defaults|install>` chooses
  them.

`--world-replay <file>` plays a recording of server traffic without a server. No recording is part of the
repository. `--space-flight <zone>` starts a space scene without a server. Both need `--screenshot <png>`
and are described in `CommandLine.h`.

## The log and crash reports

- The log is `SwgClient_recon.log` next to `SwgClient_r.exe`, or the file given with `--log-file`. With a
  profile root and no `--log-file`, it is in the profile root.
- The log of the run before is kept beside it as `SwgClient_recon.log.previous`.
- Everything the program writes to `stderr` ends up in the log as well.
- Lines to look for: `FATAL` (the reason the client stopped), `WARNING`, and `UNIMPLEMENTED` (a function
  that this code base does not implement was called; each is reported once).
- After a crash, a text report (`.txt`) and a minidump (`.mdmp`) are written into the directory of the log.
  A minidump is an image of the memory of the process and can contain your password. Do not publish it.
- A log can contain your account name, character names and the address of the server.

## When the client does not start

The client reports the reason in the log and, in an interactive run, in a message box. The exit code tells
the stage:

| Exit code | Stage | Usual reason |
|-----------|-------|--------------|
| 0 | | Normal end. |
| 2 | command line | A malformed option, a directory given with `--client` that cannot be entered, or a profile root that was refused. |
| 3 | configuration | `swgemu.cfg` is not in the working directory. Give the installation with `--client`. |
| 4 | file system | No archive of the `searchTree_` keys could be opened, or `appearance/defaultappearance.msh` could not be read through them. The log lists the archives that were not mounted. |
| 5 | window | The application window could not be created. |
| 6 | graphics | The graphics plugin could not be loaded or the Direct3D device could not be created. Check that `rasterMajor` is 7 and that `recon_s207_r.dll` is next to the executable. |
| 7 | run time | A failure after start-up. The log has the details. |

## Environment variables

Variables you may set:

| Variable | Read by | Meaning |
|----------|---------|---------|
| `SWG_CLIENT_DIR` | `Run-Client.ps1`, CMake, `terrain_heightmap.exe`, a few tests | The directory of the game installation. For `Run-Client.ps1` it replaces `-Client`. For CMake it is the first value of the cache variable of the same name (see [building.md](building.md#cmake-options)). |
| `SWG_SCCACHE_DIR`, `SWG_SCCACHE_SIZE` | the build scripts | The directory and the size limit of the compiler cache (see [building.md](building.md#the-compiler-cache)). |
| `SWGCLIENT_MEMORY_SIZE_MB` | the client | The memory limit of the client's memory manager, in megabytes, as a plain number. Without it the limit is three quarters of the physical memory, but at least 250 and at most 750. The game frees cached data when its allocations come close to the limit. |
| `SWG_PERF_PROBE_SECONDS` | the client | The interval of the `[perf]` lines in the log (frame time, memory, handles, object counts). The default is 60; `0` turns them off. |
| `SWG_PERF_PROFILE` | the client | `r` or `1` turns on a sampling profiler that writes `[prof]` lines to the log. It suspends the main thread for each sample, so it changes timing. Off by default. |
| `SWG_X87_PC53` | the client | `1` keeps the process at 53-bit floating-point precision instead of the 24 bits the original runs at. For investigation only; see [architecture.md](architecture.md#numeric-precision). |
| `SWG_DEBUG_HEAP_CHECK` | the client, Debug builds | Turns on checks of the debug heap around scene changes. The value is described in `src/shared/memory/DebugHeapCheck.h`. |

Variables that exist for the tests and the automated modes. You normally do not set them:

| Variable | Meaning |
|----------|---------|
| `SWG_RECON_PROFILE_ROOT` | The private working directory of an automated run when `--profile-root` is not given; `none` turns the automatic one off. An interactive run ignores it. |
| `SWG_RECON_MACHINE_OPTIONS` | The machine options of an automated run when `--machine-options` is not given. An interactive run ignores it. |
| `SWG_RECON_TEST_HEADLESS` | Set by the client itself for an automated run and cleared for an interactive one. Setting it by hand has no effect on the client. |
| `SWG_SMOKE_SHOTS`, `SWG_FADE_PROBE`, `SWG_RECON_RADAR_DUMP` | Directories or files into which test runs write screenshots and measurements. |
| `SWG_REPLAY_CROWD`, `SWG_REPLAY_FLY`, `SWG_REPLAY_INTRO_SPIN`, `SWG_REPLAY_OVERHEAD_MAP`, `SWG_REPLAY_BATCH_RENDERER`, `SWG_TERRAIN_INLINE_PUMP` | Switches of `--world-replay` runs. |
| `SWG_TEST_SCENE_TRANSITION`, `SWG_TEST_SCENE_CHANGE`, `SWG_TEST_OFFLINE_SCENE`, `SWG_TEST_ACTIVE_CAMERA_OPTIONS` | Additional steps of `--world-replay` runs. |
| `UI_CUI_TRACE` | Prints the first rectangles the user interface draws to `stderr`. |

`SWG_ROOT` and `SWG_BIN` are set by `scripts\setup\Enter-DevEnv.ps1` for the build; you do not set them.

## The settings program

`SwgClientSetup_r.exe` is this project's version of the settings program of the original client. It edits
the options that have to be known before the client starts (screen size, windowed mode, shader level,
detail levels, sound, joystick) and writes them to `options.cfg`.

- **Start it with the game installation as the current directory.** It opens `options.cfg` relative to the
  current directory.
- **Without arguments** it is the options editor. Choosing OK rewrites `options.cfg` completely. The file
  starts with a line that says it is generated; do not edit it by hand.
- **With arguments** it works as a launcher, as the original does: it checks the machine, rewrites
  `options.cfg` and starts `SwgClient_r.exe` from the current directory with the same arguments. This works
  only when `SwgClient_r.exe` and `recon_s207_r.dll` are in that directory. `Run-Client.ps1` does not use
  the settings program.
- It writes `rasterMajor` into `options.cfg`: `7` when the graphics adapter supports pixel shaders and
  they are not turned off in the editor, `6` otherwise, and `5` for the "safe renderer". The client of
  this project needs `7` (see [Graphics, window and sound](#graphics-window-and-sound)).
- It stores a few values in the registry under
  `HKEY_CURRENT_USER\Software\Sony Online Entertainment\StarWarsGalaxies\SwgClient` (whether crash logs and
  hardware information may be sent, and which warnings were already shown).
- On every start it looks for crash dump files named `SwgClient_?.exe-*` in the current directory, adds a
  summary of them to `minidump.log` and deletes them. The original mailed them first; that part is not
  implemented here, and nothing is sent.
- The button that resets the in-game options deletes `local_machine_options.iff` in the current directory.
- Only one instance can run at a time.

You do not need the settings program to run the client. An installation that already has an `options.cfg`
with `rasterMajor=7` works as it is, and single values can be overridden with `-s`.
