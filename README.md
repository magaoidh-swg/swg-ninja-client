# SWG Pre-CU Client

This repository contains the source code of a client for Star Wars Galaxies as it was before the Combat
Upgrade. It is a reconstruction of the Windows client of April 2005, written in C++17 for the Microsoft
compiler (MSVC).

- It contains **no game content**: no archives, models, textures, sounds or text of the game. To run the
  client you need your own game installation, and the client reads the data files from it.
- It connects to a server that is compatible with SWGEmu Core3.
- It runs on Windows only and builds with MSVC only.

## Branches

The repository has two branches:

- `original` holds the unmodified 32-bit reconstruction.
- `improved` is this branch. It builds the client as a 64-bit program, and adds the choice of Vulkan
  (through DXVK) as the renderer and the performance improvements. It does not build the 32-bit client;
  use the branch `original` for that.

Each performance improvement is behind a configuration key and can be turned off; see
[docs/improvements.md](docs/improvements.md).

## State

- **What is built.** The game client `SwgClient_r.exe`, its graphics plugin `recon_s207_r.dll` (Direct3D 9)
  and the setup program `SwgClientSetup_r.exe` (an options editor), all for 64-bit Windows (x64). The small
  32-bit helper program `hlslHelper.exe` can be built as well. The client needs it only when it does not
  compile its HLSL vertex programs in its own process (see [docs/x64.md](docs/x64.md)).
- **64-bit.** The original client is a 32-bit program. [docs/x64.md](docs/x64.md) describes what the 64-bit
  client does where the two differ.
- **Not every code path of the original is present.** A path that is missing writes a line that contains
  `UNIMPLEMENTED` to the client log and does nothing. It never pretends to have done the work. Search the
  log for that word when a feature does not react.
- **Tests.** The directory `tests/` holds test programs that are registered with CTest. Almost all of them
  need no game data; the two that do (`environment_unit_test` and `music_unit_test`) are reported as skipped
  without it. They check parts of the code; they are not a proof that the client behaves like the original
  everywhere.
- **No warranty.** The software is provided as it is; see [LICENSE](LICENSE).

## Requirements

To build:

- Windows on a 64-bit PC, with PowerShell 5.1 or later.
- MSVC with the Windows SDK (C++17, the x64 compiler, and the x86 compiler for the helper program), CMake
  and Ninja. The script `scripts\setup\Install-Toolchain.ps1` downloads all of them into `tools\bin`
  without administrator rights. A Visual Studio installation with the "Desktop development with C++" tools
  works as well.
- Python 3 on `PATH`, if the script is to download the portable MSVC. A few tests are Python scripts.

To run:

- A game installation of your own: the directory that holds `swgemu.cfg` and the `.tre` archives.
- 64-bit Windows with Direct3D 9. For the Vulkan renderer, a graphics driver with Vulkan support; DXVK
  itself is included (see [docs/renderer.md](docs/renderer.md)). Without Vulkan the client falls back to
  Direct3D 9 by itself.
- A server to connect to.

## Quick start

Run the commands in PowerShell, in the root directory of the repository.

1. Install the build tools. The switch `-AcceptMsvcLicense` downloads the portable MSVC and the Windows SDK;
   by using it you accept the license terms of Microsoft Visual Studio. Without the switch only CMake and
   Ninja are downloaded, and an installed Visual Studio is used.

       scripts\setup\Install-Toolchain.ps1 -AcceptMsvcLicense
       scripts\setup\Test-Environment.ps1

2. Build the client:

       scripts\build\Build.ps1 -Config Release

   The output is in `build\x64-release\bin`. The test programs are not built by default; add
   `-WithTests` to build them too (it takes longer), after which `scripts\build\Test.ps1` can run them.

3. Make a copy of your game installation. The client writes its profiles and options into the directory it
   runs on, so do not point it at the installation you play with.

4. Run the client on the copy:

       scripts\build\Run-Client.ps1 -Client "C:\path\to\copy-of-installation"

   The client starts with the splash screen and the login page. The address of the login server comes from
   the configuration of the installation; see [docs/configuration.md](docs/configuration.md).

The log `SwgClient_recon.log` is written to `build\x64-release\bin`. It is the first place to look when
something goes wrong.

Every script builds and runs the 64-bit client by default (`-Arch x64`). `-Arch x86` is there only for the
32-bit helper program, which `scripts\build\Build-HlslHelper.ps1` builds. The 32-bit client is on the
branch `original`. [docs/building.md](docs/building.md) has the details, the CMake presets and options, the
tests and the packaging.

## Repository layout

| Path | Contents |
|------|----------|
| `src/shared/` | Engine libraries that do not depend on the client, one directory per library. |
| `src/client/` | Client libraries: graphics, audio, input, animation, user interface, game logic. |
| `src/game/client/application/` | The programs `SwgClient` and `SwgClientSetup`. |
| `src/tools/hlslHelper/` | How the client compiles HLSL: through a system compiler DLL, or the 32-bit helper program. |
| `src/third_party/dpvs/` | The visibility-culling library of the client (code of this project). |
| `src/third_party/minimp3/` | A vendored MP3 decoder. |
| `third_party/libjpeg-6b/` | The JPEG library of the Independent JPEG Group, used for screenshots. |
| `third_party/dxvk/` | DXVK's `d3d9.dll` (release 3.2, unmodified), the Vulkan renderer. |
| `cmake/` | CMake modules. |
| `scripts/setup/` | PowerShell scripts that install and enter the toolchain. |
| `scripts/build/` | PowerShell scripts that configure, build, test, run and package. |
| `tests/` | Test programs, registered with CTest. |
| `docs/` | The documents listed below. |

The directories `build/`, `out/` and `tools/bin/` are created by the scripts and are not tracked by git.

## Documentation

- [docs/building.md](docs/building.md): the toolchain, configure, build, test and package, with the commands
  and their options.
- [docs/configuration.md](docs/configuration.md): the game installation, the configuration files and the
  login server, the command line, the environment variables, the setup program.
- [docs/architecture.md](docs/architecture.md): how the client is put together. Libraries, start-up, main
  loop, graphics plugin, user interface, network.
- [docs/improvements.md](docs/improvements.md): the `[ClientImprovements]` keys, and how to turn each
  improvement off.
- [docs/renderer.md](docs/renderer.md): Direct3D 9 or Vulkan through DXVK. The choice, the set-up, the
  fallback.
- [docs/x64.md](docs/x64.md): the 64-bit client, how it differs from the 32-bit original, and what the x86
  presets still build.
- [docs/contributing.md](docs/contributing.md): the conventions of the code, adding code and tests, what
  must never be committed, reporting a problem.

## Licence and third-party notices

The code of this project is released under the MIT licence. The text is in
[LICENSE](LICENSE).

Three directories hold code or binaries of other authors under their own terms:

- `third_party/libjpeg-6b/` is a part of the JPEG library of the Independent JPEG Group, release 6b,
  copyright Thomas G. Lane. Its terms are the section "LEGAL ISSUES" of
  [third_party/libjpeg-6b/README](third_party/libjpeg-6b/README). This software is based in part on the
  work of the Independent JPEG Group.
- `src/third_party/minimp3/` is the MP3 decoder minimp3 by lieff, dedicated to the public domain under
  CC0 1.0. The text is in [src/third_party/minimp3/LICENSE](src/third_party/minimp3/LICENSE).
- `third_party/dxvk/` holds `d3d9.dll` of [DXVK](https://github.com/doitsujin/dxvk) 3.2, the Vulkan
  renderer, unmodified, copyright Philip Rebohle and the other DXVK authors, under the zlib/libpng licence
  in [third_party/dxvk/LICENSE](third_party/dxvk/LICENSE).
  [third_party/dxvk/README.md](third_party/dxvk/README.md) names the release and the checksums. It is the
  only binary in the repository. The build copies it, with its licence, into `bin\dxvk`, and the x64
  package of `scripts\build\Package.ps1` contains it as `dxvk\d3d9.dll` and `dxvk\LICENSE.txt`.

The repository and the packages contain no other third-party code and no other third-party binaries. The
libraries of a game installation and the Microsoft build tools are obtained separately and remain under
their own licences.

## Trademarks

Star Wars Galaxies and related names are trademarks of their respective owners. This project is not
affiliated with them and is not endorsed by them. It distributes no game content.
