# Star Wars Galaxies Pre-CU client

This repository is a reconstruction, in C++17, of the Star Wars Galaxies Pre-CU client for Windows as it
was in April 2005. It is source code only. It builds a client executable, its Direct3D 9 graphics plugin
and a settings program.

- **It contains no game content.** There are no archives, models, textures, sounds or texts of the game in
  this repository. To run the client you need your own game installation; the client reads its archives,
  its configuration files and a few of its DLLs at run time.
- **It plays on servers that are compatible with SWGEmu Core3.** No server is part of this repository.
- **It aims to behave like the original client**, including behaviour that looks odd. Where the code does
  something unusual because the original does, a comment says so.

Star Wars, Star Wars Galaxies and related names are trademarks of their respective owners, and SWGEmu is
the name of an independent project. This project is not affiliated with, endorsed by or sponsored by any of
them. The names are used here only to say what the software is compatible with.

## Branches

- `original` (this branch) is the 32-bit client as reconstructed.
- `improved` adds a 64-bit build and optional improvements.

## State

What can be said from the source tree:

- The build produces three programs: the client `SwgClient_r.exe`, the graphics plugin `recon_s207_r.dll`
  and the settings program `SwgClientSetup_r.exe`. The code is about 1,800 `.cpp` files and 1,900 headers
  under `src/`, in more than 200 static libraries, with about 200 test directories under `tests/`.
- The client is 32-bit only on this branch and builds only with the Microsoft C++ compiler.
- The client contains the start-up of the original, the user interface (splash, login, galaxy and
  character selection, character creation, the in-game screens), the network session with a login server
  and a connection server, and the ground and space scenes.
- It is not complete. A function that is not implemented writes one line that contains `UNIMPLEMENTED`
  to the log when it is first called, and the client keeps running.
- Limits that are visible in the code:
  - Only the graphics plugin for `rasterMajor=7` (Direct3D 9 with vertex and pixel shaders) exists. The
    configuration has to select it.
  - Vertex programs written in HLSL are compiled with the shader compiler inside the `s207_r.dll` of the
    game installation, so that file has to be present there.
  - No XML parser is included. A request for an XML document is logged as `UNIMPLEMENTED`.
  - The settings program does not send crash reports or hardware information by mail as the original did.

This document makes no statement about which game features work without faults or which tests pass on your
machine. Build it, run the tests and read the log.

## Requirements

To build:

- Windows on a 64-bit x86 machine, with PowerShell;
- the Microsoft C++ compiler for x86, CMake and Ninja. A script installs all of them into the checkout
  without administrator rights; it needs internet access and Python 3. An installed Visual Studio with the
  x86 C++ tools can be used instead of the compiler the script downloads.

To run:

- a graphics adapter with Direct3D 9 support for vertex and pixel shaders;
- your own installation of the Star Wars Galaxies Pre-CU client as used with SWGEmu (the directory that
  holds `swgemu.cfg` and the `.tre` archives);
- a server compatible with SWGEmu Core3 to log in to.

## Quick start

Run these commands in PowerShell, in the root of the checkout.

```powershell
# 1. Install the tools into tools\bin (once), and check them
powershell -ExecutionPolicy Bypass -File scripts\setup\Install-Toolchain.ps1
powershell -ExecutionPolicy Bypass -File scripts\setup\Test-Environment.ps1

# 2. Build the Release configuration into build\x86-release\bin
powershell -ExecutionPolicy Bypass -File scripts\build\Build.ps1

# 3. Optional: run the tests (two of them are skipped without a game installation)
powershell -ExecutionPolicy Bypass -File scripts\build\Test.ps1

# 4. Run the client against your game installation
powershell -ExecutionPolicy Bypass -File scripts\build\Run-Client.ps1 -Client "C:\path\to\installation"
```

Before step 1, read the note about the compiler download and its licence terms in
[docs/building.md](docs/building.md#installing-the-toolchain).

Before step 4:

- Use a copy of your installation, not the directory you play with. The client saves options and profile
  files into it.
- The installation's configuration must contain `rasterMajor=7` in the section `[ClientGraphics]`. If it
  does not, add `-ClientArgs '-s ClientGraphics rasterMajor=7'` to the command.
- The login server is taken from the configuration files of the installation.
  [docs/configuration.md](docs/configuration.md#the-login-server) explains the keys and how to override
  them for one run.

The client writes its log to `build\x86-release\bin\SwgClient_recon.log`; `Run-Client.ps1` prints it when
the client exits. If the client does not start, the last `FATAL` line of the log and the exit code say why
(see [docs/configuration.md](docs/configuration.md#when-the-client-does-not-start)).

## Repository layout

| Path | Contents |
|------|----------|
| `src/shared/` | Libraries that do not depend on graphics, sound or input: foundation, files, math, objects, network, game data. |
| `src/client/` | Client libraries: graphics and the Direct3D 9 plugin, appearances, animation, particles, terrain, audio, input, the game, the user interface. |
| `src/game/client/application/SwgClient/` | The client executable: `WinMain`, the command line, and the code that binds the libraries together. |
| `src/game/client/application/SwgClientSetup/` | The settings program. |
| `tests/` | The tests, one directory per area, registered with CTest. |
| `third_party/libjpeg-6b/` | The JPEG library of the Independent JPEG Group, used to write JPEG screenshots. |
| `scripts/setup/` | PowerShell scripts that install and check the toolchain and set up the build environment. |
| `scripts/build/` | PowerShell scripts that configure, build, test, run and package. |
| `docs/` | The documents listed below. |
| `CMakeLists.txt`, `CMakePresets.json` | The top-level build and its two presets, `x86-release` and `x86-debug`. |

Build output goes to `build/`, packages to `out/` and the downloaded tools to `tools/bin/`. All three are
ignored by git.

## Documentation

| Document | Contents |
|----------|----------|
| [docs/building.md](docs/building.md) | Prerequisites, installing the toolchain, configuring, building, testing and packaging; the presets and CMake options; the compiler cache; troubleshooting of the build. |
| [docs/configuration.md](docs/configuration.md) | The game installation and how the client finds it, the configuration files and the login server, the command line, the log, the environment variables, the settings program. |
| [docs/architecture.md](docs/architecture.md) | How the code is organised: the libraries, start-up, the main loop, shutdown, the file system, the graphics plugin, the user interface, the network layer, and the interfaces between libraries. |
| [docs/contributing.md](docs/contributing.md) | Conventions of the code, how to add code and tests, what must never be committed, and how to report a problem. |

## Licence

The code in this repository is published under the MIT licence; see [LICENSE](LICENSE). The licence covers
this code only. It gives no rights to the game, its content or its trademarks.

### Third-party notices

- `third_party/libjpeg-6b/` contains an unmodified part of release 6b of the JPEG library of the
  Independent JPEG Group. It has its own licence, which is the section "LEGAL ISSUES" of
  [third_party/libjpeg-6b/README](third_party/libjpeg-6b/README). The graphics plugin links this library:
  this software is based in part on the work of the Independent JPEG Group.
- The toolchain script downloads CMake, Ninja, sccache and the Microsoft C++ compiler with the Windows SDK
  from their publishers. They are not part of this repository and have their own licences.
- `dpvs.dll`, `Mss32.dll` and `s207_r.dll` are files of the game installation that the client loads at run
  time. They are not part of this repository and are not distributed with it.

## Reporting problems

See [docs/contributing.md](docs/contributing.md#reporting-a-problem).
