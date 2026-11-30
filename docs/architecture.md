# Architecture

This document describes how the client is put together: where the code is, what the libraries do, how the
program starts, runs and stops, and which rules a change has to respect. It describes the code as it is in
this repository. To build and run the client see [building.md](building.md). The configuration files are
described in [configuration.md](configuration.md).

The client is a reconstruction of the Star Wars Galaxies Pre-CU Windows client of April 2005, written in
C++17 for MSVC. It contains no game content. It reads the data files of a game installation that the user
provides, and it connects to a server that is compatible with SWGEmu Core3.

## Contents

- [Source layout](#source-layout)
- [Programs](#programs)
- [The main libraries](#the-main-libraries)
- [Start-up](#start-up)
- [The main loop](#the-main-loop)
- [Shutdown](#shutdown)
- [Configuration files](#configuration-files)
- [The file system](#the-file-system)
- [The graphics plugin](#the-graphics-plugin)
- [The user interface](#the-user-interface)
- [The network layer](#the-network-layer)
- [Host, Externals and Services interfaces](#host-externals-and-services-interfaces)
- [The precision code](#the-precision-code)
- [Original addresses in the code](#original-addresses-in-the-code)
- [The log and missing code](#the-log-and-missing-code)

## Source layout

| Path | Contents |
|------|----------|
| `src/shared/` | Engine libraries that do not depend on the client, one directory per library. |
| `src/client/` | Client libraries: graphics, audio, input, animation, user interface, game logic. |
| `src/game/client/application/` | The programs `SwgClient` and `SwgClientSetup`. |
| `src/tools/hlslHelper/` | How the plugin compiles HLSL: through a system compiler DLL, or the 32-bit helper program. |
| `src/third_party/dpvs/` | The visibility-culling library of the client (see [x64.md](x64.md)). |
| `src/third_party/minimp3/` | A vendored MP3 decoder (CC0), used by the audio back end. |
| `third_party/libjpeg-6b/` | The IJG JPEG library, release 6b, used for JPEG screenshots. |
| `cmake/` | CMake modules: the architecture check, the assembly routines, the test set-up. |
| `scripts/setup/`, `scripts/build/` | PowerShell scripts: toolchain, configure, build, run, test, package. |
| `tests/` | Test programs, registered with CTest. |

Each library is a CMake target with its own `CMakeLists.txt`. The top-level `CMakeLists.txt` adds the
directories one by one, in dependency order, and the comment beside each `add_subdirectory` line names the
classes that the directory holds. That file is the quickest index of the code.

Includes are flat. A library publishes its own directory with `target_include_directories(... PUBLIC ...)`,
and code that links the library writes `#include "Vector.h"` without a path. To find a header, search for
the file name:

    git ls-files "*/Plane.h"

A few header names exist more than once. `Iff.h` and `TreeFile.h` exist in `src/shared/file` and in
`src/shared/sharedFile`, and `CommandLine.h` exists in three places. The `CMakeLists.txt` of a target decides
which one the target sees.

## Programs

| Target | Output | What it is |
|--------|--------|------------|
| `SwgClient` | `SwgClient_r.exe` | The game client. |
| `recon_s207_r` | `recon_s207_r.dll` | The graphics plugin (Direct3D 9). The client loads it at start-up. |
| `SwgClientSetup` | `SwgClientSetup_r.exe` | The options editor and launcher. It writes `options.cfg`. |
| `hlslHelper` | `hlslHelper.exe` | A 32-bit helper process that compiles HLSL programs, when needed (see [x64.md](x64.md)). |

`WinMain` of the client is in `src/game/client/application/SwgClient/ClientMain.cpp`. The plugin is in
`src/client/graphics/Direct3d9`, and the setup program in `src/game/client/application/SwgClientSetup`.

The client, the plugin and the setup program are 64-bit programs. `hlslHelper.exe` is the only 32-bit
program; it is built from the x86 presets (see [building.md](building.md)).

All outputs go to `build/<preset>/bin`. The executables and the plugin link the C runtime statically, so
they need no Visual C++ redistributable.

## The main libraries

### Shared libraries (`src/shared`)

| Directory | What it does |
|-----------|--------------|
| `foundation` | The base: clock and frame limiter, window and message pump, exit chain, x87 control. |
| `config` | `ConfigFile`, the reader of the `.cfg` files. |
| `file`, `sharedFile` | The virtual file system (`TreeFile`), the IFF reader, the asynchronous loader. |
| `memory`, `thread` | The memory limit and allocation counters; the thread classes. |
| `math`, `random` | Vectors, transforms, quaternions, planes, palettes; random number generators. |
| `object`, `container` | `Object`, appearances, properties, the alter scheduler; containers and slots. |
| `objectTemplate`, `objectDynamics` | Object templates; dynamics and movement tables. |
| `collision`, `pathfinding` | Collision primitives, floors, the collision world; path graphs. |
| `terrain` | The procedural terrain generator and the shared part of the terrain appearance. |
| `network` | The UDP session library, connections, archives and the network messages. |
| `messageDispatch`, `autoDelta` | Message emitters and receivers; delta-encoded variable containers. |
| `unicode`, `localization` | Unicode strings; string tables and string ids. |
| `utility`, `game`, `skillSystem` | Data tables, option managers; data of resources, ships, skills. |
| `customization`, `customizationData` | Customization variables of objects (colours, shapes). |
| `ioWin`, `inputMap` | The stack of input/output windows; the mapping from keys to game messages. |
| `debug`, `diagnostics`, `log` | The client log (`Log`), debug flags and tools, the `LogManager`. |
| `crashReport` | The crash capture: text reports and minidumps. |
| `runtimeProbe`, `frameStutter` | Optional run time measurements that go to the log. |
| `clientImprovements` | The reader of the keys in [improvements.md](improvements.md). |
| `fastAlters`, `groundLoadWork`, `boundedCaches` | Switches of improvements for the shared libraries. |

`foundation` holds `Clock`, `Os`, `ExitChain`, `FloatingPointUnit`, CRC strings, memory block managers and
`SetupSharedFoundation`, which installs them.

`file` is the virtual file system the client runs on. `sharedFile` is a second implementation of the same
classes that follows the class structure of the original more closely (file streams, the asynchronous
loader); `image` and `xml` link it. Both define `TreeFile` and `Iff`, so a target links one or the other,
never both.

### Client libraries (`src/client`)

| Directory | What it does |
|-----------|--------------|
| `graphics/core`, `graphics/shader` | The engine side of rendering: `Graphics`, textures, buffers, shaders. |
| `graphics/shaderPrimitiveSet` | The drawable part of meshes. |
| `graphics/renderWorld`, `graphics/dpvs` | The scene render (cells, portals, lights); the culling bridge. |
| `graphics/ClientGraphics` | The interface between the executable and the graphics plugin. |
| `graphics/Direct3d9` | The graphics plugin. |
| `object`, `objectSpecial`, `appearance` | Mesh and detail-level appearances; sprites, beams, shadows. |
| `skeletalAnimation`, `animation` | Skeletons, skinned meshes, animation controllers, playback scripts. |
| `particle`, `environment`, `water`, `flora` | Particle effects, sky and weather, water, plants. |
| `terrain` | The client's terrain rendering. |
| `textureRenderer`, `blueprintTextureRenderer` | Textures that are drawn at run time from templates. |
| `audio` | Sound and music. `audio/backend` is the project's own audio back end. |
| `directInput` | Keyboard, mouse and joystick input through DirectInput. |
| `ui`, `uiData`, `uiMenu` | The widget library and the loader of the `.ui` files. |
| `userInterface`, `cuiGame` | The layer between the widget library and the engine (`Cui*` classes). |
| `cuiWidgets`, `cuiWidgets3d` | Widgets that draw game content: the radar, 3D object viewers. |
| `swgUserInterface` | The screens of the game (`SwgCui*` classes), one subdirectory per group. |
| `game` | The game logic of the client, one subdirectory per area. |
| `x87` | Floating point routines of the client libraries (see "The precision code"). |

In `src/client/game`, `core` holds `Game` and the scenes, `object` the creature, tangible and player
classes, `gameNetwork` the connections to the servers. Other subdirectories are named after their area:
`command`, `combat`, `ship`, `world`, `crafting`, `commerce` and so on.

## Start-up

`WinMain` first sets the limit of the memory manager, from the environment variable
`SWGCLIENT_MEMORY_SIZE_MB` or else from the physical memory of the machine, and then runs `clientMain`. The
steps of `clientMain`, in order:

1. **Command line.** `CommandLine::parse` reads the options. `--client <dir>` names the game installation.
   `-s <Section> <key=value>` overrides one configuration key. The header `CommandLine.h` in the `SwgClient`
   directory lists every option.
2. **Log and crash capture.** The log `SwgClient_recon.log` is opened next to the executable (`--log-file`
   names another file). The log of the previous run is kept as `SwgClient_recon.log.previous`. Everything
   that is written to `stderr` goes into the log too. Handlers for unhandled exceptions and abnormal exits
   are installed; a crash writes a text report and a minidump next to the log.
3. **Working directory.** The client changes to the directory given with `--client`, or stays in the current
   directory. Relative paths (configuration, archives, profiles) are relative to the working directory.
4. **Configuration.** `swgemu.cfg` is read from the working directory, then the command line overrides are
   appended (see [Configuration files](#configuration-files)). Without this file the client stops.
5. **Foundation.** `SetupSharedFoundation::install` installs the clock, the frame rate limit, the exit chain
   and `Os`, which creates the application window. The floating point precision is selected here (see
   [The precision code](#the-precision-code)).
6. **File system.** A `TreeFile` is created, every `[SharedFile] searchTree_<sku>_<priority>` entry of the
   configuration is mounted, and one small file is read as a check. Without a mounted archive the client
   stops.
7. **Shared libraries.** Each one is installed by its `SetupShared...::install` function, in this order:
   math, the asynchronous loader, utility (data tables, option managers), random, log, object, game,
   terrain, XML, pathfinding.
8. **Audio.** An audio back end is bound and `SetupClientAudio::install` starts it. When no back end can be
   bound the client runs without sound.
9. **Graphics.** `ClientGraphicsSetup::install` loads the graphics plugin and creates the device (see
   [The graphics plugin](#the-graphics-plugin)).
10. **Input and client libraries.** `IoWinManager`, DirectInput, then the client object, animation, skeletal
    animation, texture renderer and particle libraries, and the game configuration (`ConfigClientGame`).
11. **Game and user interface.** `SetupClientGame::install` installs the object and world systems of the
    game, and `CuiRuntime::install` builds the user interface (see
    [The user interface](#the-user-interface)).
12. **Run.** `CuiRuntime::run` calls `Game::install` and enters the main loop. The first screens are the
    splash screen and the login page.

The exit code of the process tells where a start failed:

| Code | Meaning |
|------|---------|
| 0 | Success. |
| 2 | Bad command line, or the working directory could not be set. |
| 3 | `swgemu.cfg` could not be opened. |
| 4 | No archive could be mounted, or the check file could not be read. |
| 5 | The application window was not created. |
| 6 | The graphics plugin or the device could not be installed. |
| 7 | A failure at run time. |

The command line also has modes that exist for the tests and for debugging: a fixed number of frames
(`--smoke`), a debug scene with a free camera (`--debug-scene`), and offline scenes that need no server
(`--world-replay`, `--space-flight`). In the automated modes the client opens no message boxes, acquires no
real input devices, runs in a window, and works in a private copy of the profile and option files
(`ProfileRoot.h`).

## The main loop

One frame is `Game::runGameLoopOnce` in `src/client/game/core/Game.cpp`. `CuiRuntime::run` calls it until the
window is closed or the game asks to quit. The steps of a frame:

1. `Os::update` applies the floating point control word, pumps the window messages and updates the clock.
   The frame time comes from `Clock::frameTime`.
2. Memory bookkeeping, and the callbacks of the files that the asynchronous loader has finished.
3. `GameScheduler::alter` runs callbacks that were scheduled for a later time.
4. Input: `DirectInput::update` reads the devices and queues events for the `IoWinManager`.
5. Network: every 0.05 seconds `GameNetwork::update` sends and receives, and the received messages are
   dispatched.
6. Managers that work once per frame: the command queue, object attributes, waypoints, draft schematics.
7. `IoWinManager::processEvents` gives the windows on its stack the queued events and the time step. The
   scene (for example `GroundScene`) is one of these windows, and its update alters the objects of the
   world. The user interface (`CuiIoWin`) is kept on top of the stack, so it sees input first.
8. `CuiManager::update` updates the user interface.
9. Sound is updated, and the texture renderers do the work they have queued.
10. Drawing: `Graphics::beginScene`, `IoWinManager::draw` (the scene draws the world, the user interface
    draws on top), `Graphics::endScene`, `Graphics::present`.
11. `Clock::limitFrameRate` waits until the frame has lasted as long as the frame rate limit asks.

The original client runs at 30 frames a second, and some of its rules depend on that rate. When the client
runs at another rate (see `frameRateLimit` in [improvements.md](improvements.md)), the class `HighFrameRate`
feeds those rules the frames of a 30 frames a second clock: the network pump, the schedulers, the clock of
the user interface and others. This is why some of the steps above do not simply use the frame time.

## Shutdown

When the loop ends, the teardown runs in a fixed order:

1. `CuiRuntime::shutdown`: the scene is told to quit and is deleted, both network connections are
   disconnected, the user interface is removed (`CuiManager::remove`), and the host bindings are reset.
2. `SetupSharedFoundation::remove` runs the exit chain. An `install` function registers its `remove`
   function with `ExitChain::add` when it runs. The chain calls the functions in the reverse order of their
   registration; an entry with a higher priority runs earlier. The graphics device and the plugin go away
   here.
3. The file system and the configuration are released, the log is closed, and `WinMain` returns the exit
   code.

A new subsystem that needs cleanup should register a function with `ExitChain::add` in its `install`
function, as the existing ones do, so that it is removed while the systems it uses still exist.

## Configuration files

`ConfigFile` (`src/shared/config`) reads text files of this form:

    # a comment (a line can also start with ;)
    [ClientGraphics]
        screenWidth=1920
        windowed=1
    .include "options.cfg"

- A line `[Section]` starts a section, and `key=value` defines a key in it. Quotes around a value are
  removed.
- `.include "file"` reads another file at that point. The path is relative to the including file. A file
  that does not exist is skipped, and the client notes it in the log.
- A key may be defined more than once. A lookup returns the last definition, so a later file or line
  overrides an earlier one. Lookups ignore the case of section and key names.
- A reader asks with a default (`getKeyBool`, `getKeyInt`, `getKeyFloat`, `getKeyString`), so an absent
  key is never an error. `getKeyBool` accepts `true`, `yes`, `on`, `false`, `no`, `off` and numbers.

The client loads, in this order: `swgemu.cfg` from the working directory with all its includes; then the
overrides of two environment variables that exist for test runs (`SWG_CLIENT_IMPROVEMENTS` and
`SWG_CLIENT_FRAME_RATE_LIMIT`); then every `-s <Section> <key=value>` of the command line. Because the last
definition wins, the command line decides.

Most libraries read their keys once, in their `install` function, into a `Config...` class
(`ConfigClientGame`, `ConfigClientGraphics`, `ConfigSharedFoundation`). The graphics plugin cannot link the
`ConfigFile` object of the executable, so it asks through functions that the executable exports (see
[The graphics plugin](#the-graphics-plugin)).

Options that the player changes inside the game are not stored in `.cfg` files. They are saved in files of
their own in the working directory: `swgemu_machineoptions.iff` for the machine, and files under
`profiles/<account>/<galaxy>/` for an account and its characters.

## The file system

All game data is read through `TreeFile`. A lookup by path first looks for a loose file under the working
directory and then searches the mounted TRE archives by priority. The archives are the `.tre` files of the
game installation, named by the `[SharedFile] searchTree_<sku>_<priority>` keys of the configuration. Most
data files are IFF files, which are read with `Iff`: nested forms and chunks that are identified by
four-character tags.

The asynchronous loader reads the files of a loading scene ahead on a thread of its own. With the
`parallelLoading` improvement the archives are also indexed and memory mapped, and worker threads
decompress files. The bytes that a read returns are the same either way.

## The graphics plugin

The client does not call Direct3D itself. As in the original design, rendering is a plugin DLL behind a
table of functions.

- **Loading.** The executable formats the plugin name from `[ClientGraphics] rasterMajor`
  (`recon_s2%02d_r.dll`) and loads it by name, so Windows finds it beside the executable. This repository
  builds one plugin, `recon_s207_r.dll`, so `rasterMajor` has to be 7. The built-in default is 5, so the
  configuration must set the key.
- **The table.** The plugin exports `GetApi`, which returns the table `Gl_api`: 104 function pointers,
  declared in `GraphicsApi.h` and `GlApiSlots.inc` in `src/client/graphics/ClientGraphics`.
  `Graphics::install` calls `verify()` and then `install()` with a `Gl_install` structure (window, size,
  bit depths, windowed or full screen). After that every `Graphics::` function forwards to a slot of the
  table. The order of the slots is the interface and must not be changed.
- **Services of the executable.** The plugin calls back into the executable for reports and fatal errors,
  configuration keys (`ConfigFile::getKeyBool`, `getKeyInt`), memory, file access and a few engine classes.
  The executable exports these functions under the decorated C++ names listed in `DllExportNames.h`, and
  the plugin looks them up with `GetProcAddress`. `DllExportServices` connects them to the objects of the
  client at start-up.
- **Extensions.** The plugin also exports a few functions that the original interface does not have. Their
  names start with `Recon_` (for example `Recon_GetSkinningApi`, the GPU skinning interface). The engine
  looks them up with `GetProcAddress` and works without them when they are absent.

Each of the two modules has its own copy of the C runtime, so the interface passes no object that one
runtime would have to free for the other.

Which Direct3D 9 implementation the plugin runs on, the one of Windows or DXVK, is described in
[renderer.md](renderer.md).

## The user interface

The user interface has three layers:

1. **The widget library** (`src/client/ui`, `uiData`, `uiMenu`). `UILoader` reads the `.ui` files of the
   game data, starting with `ui/ui_root.ui`, and creates one object per tag: pages, buttons, text, lists,
   styles. The result is a tree under a root page that `UIManager` owns. The layout and the look of every
   screen come from these data files, not from code.
2. **The engine bridge** (`src/client/userInterface`). `CuiManager::install` creates the `UIManager`, the
   canvases that draw widgets through `Graphics`, the fonts and the root page. It opens `CuiIoWin`, the
   window on the `IoWinManager` stack that turns input events into messages for the widgets.
3. **Mediators** (`src/client/swgUserInterface`, `src/client/cuiGame`). A mediator (`CuiMediator`) is the
   code behind one page: it finds its widgets by name, fills them, and reacts to their events.
   `CuiMediatorFactory` maps a name to the path of a page and to the mediator class. The registrations are
   made by the `...Setup` functions of the screen libraries with `CuiMediatorFactory::addConstructor`. A
   screen is opened with `CuiMediatorFactory::activate` and its name.

Managers in `src/client/cuiGame` hold the state that outlives a screen: chat, combat text, settings, icons,
system messages. The widgets that show 3D objects and the radar are loader extensions. Their libraries
(`cuiWidgets3d`, `cuiWidgets`) register them before the root page is read.

The widget library uses a naming style of its own (`GetProperty`, `mText`); see
[contributing.md](contributing.md).

## The network layer

From the bottom up:

- **`src/shared/network/UdpLibrary`** is the UDP session protocol that the game servers speak.
  `UdpManager` owns the socket and `UdpConnection` is one session: the handshake, reliable and unreliable
  channels, fragmentation, acknowledgements, and the checksum, encryption and compression of a session.
- **`src/shared/network/connection`**: `Connection` wraps a session, and `NetworkHandler` runs all
  connections. Outgoing messages are packed and sent when the handler updates. Incoming packets are split
  into messages and dispatched.
- **`src/shared/network/archive`, `networkMessages`, `messages`**: `Archive::ByteStream` and the message
  classes. A `GameNetworkMessage` is identified by the CRC of its name and packs its members into a byte
  stream. Object state arrives as baseline and delta messages (`BaselineMessages`, `autoDelta`), actions
  on objects as object controller messages (`ObjControllerMessages`).
- **`src/client/game/gameNetwork`**: `GameNetwork` is the one place the client sends from. It owns the
  connection to the login server (`LoginConnection`) and the connection to the connection server of a
  galaxy (`ConnectionServerConnection`), and it holds the login token and the selected galaxy.
- **Dispatch.** Received messages are emitted through the classes of `src/shared/messageDispatch`
  (`Emitter`, `Receiver`, `Transceiver`). A class that wants a message type connects a receiver for it.
  The scene, the object classes and the managers of the user interface all listen this way.

The address of the login server comes from the configuration: `[ClientGame] loginServerAddress` and
`loginServerPort` (the defaults are `localhost` and 44453), or a numbered list `loginServerAddress0`,
`loginServerPort0`, `loginServerAddress1` and so on. See [configuration.md](configuration.md). The user
types the account name and the password into the login page.

## Host, Externals and Services interfaces

A library often needs a function of a class that lives in another library, sometimes one that is higher in
the dependency order. Such a call does not go to the other class directly. It goes through a small
interface that the calling library declares itself and that code outside the library fills in. About a
hundred headers under `src/` declare such interfaces. Their names end in `Host.h`, `Externals.h`,
`Services.h`, `Hooks.h` or `Seams.h`. The names are not strict, but there are three shapes:

**A table of functions in a namespace.** Examples: `ObjectExternals`, `CameraExternals`,
`GameNetworkExternals`.

    namespace CameraExternals
    {
        struct Hooks { ... };
        Hooks &hooks();
        void resetHooks();
    }

**A table of functions in a class or a struct.** A nested `struct Services` with
`static Services &services()` (for example `GroundSceneReceiver::services()`), or a plain struct with
`get()`, `set()` and `reset()` functions beside it (for example `GraphicsHost` with `GraphicsHostServices`).

**A host class.** A class with virtual functions, `static void setHost(Host *)` and `static Host &get()`.
Examples: `CuiManagersHost`, `SwgCuiTravelHost`.

The entries of a table are function pointers or `std::function` objects. The comment on an entry says which
function of which class it stands for:

    // RenderWorld::drawScene(camera) -- the whole portal / DPVS render of one camera
    void (*renderWorldDrawScene)(Object *camera);

**Defaults.** An entry that nobody filled in has a default. A query answers with a neutral value ("no
player", "not in space", false). An entry that should do something logs `UNIMPLEMENTED: <what>` once and
does nothing. A default never reports success for work that it did not do.

**Where the production bindings are installed.** In the code that can see both sides:

- `src/game/client/application/SwgClient`: `ClientMain.cpp` (file system, audio and object hooks of the
  start-up), `ClientGraphicsSetup.cpp` (the hosts of the graphics library), `ClientGameHosts.cpp`
  (`CuiManagersHost` and the host of the trade manager), `CuiRuntime.cpp` (the login screens and the
  network hooks).
- `src/client/game/core`: `SetupClientGame.cpp` and the `*Bindings.cpp` files beside it bind the object,
  world, terrain and network libraries to each other.
- `src/client/cuiGame/hosts`: `ClientScreenHosts::installAll` installs the hosts of the game screens.
  `ClientScreenHosts::getDefaultHostNames` lists the screen hosts that are still defaults.
- Files named `*Bindings.cpp` inside a library bind that library to its neighbours, for example
  `src/client/game/audio/AudioBindings.cpp`.

To find what a hook really calls, search for the code that assigns it, and read the assigned function:

    git grep -n "CameraExternals::hooks()" src
    git grep -n "CuiManagersHost::setHost" src

**How tests replace them.** A unit test links only the library under test. It leaves the defaults in place,
or assigns its own functions and restores the defaults afterwards:

    ObjectExternals::hooks().worldIsInstalled = &fakeWorldIsInstalled;
    ...
    ObjectExternals::resetHooks();

    CuiManagersHost::setHost(&fakeHost);
    ...
    CuiManagersHost::setHost(nullptr);

When you add a call from one library into another, follow the pattern that the library already uses: add an
entry with a default and a comment, and bind it in the place that binds its neighbours.

## The precision code

Some arithmetic in this code base looks needlessly complicated. That is deliberate, and it must not be
"simplified".

The original client is x87 floating point code. It runs with the x87 precision control set to 24 bits, and
its intermediate results stay in registers: every add, subtract, multiply and divide is rounded to the
selected precision, and a value becomes a `float` only where it is stored to memory. The result of an
expression therefore depends on the order of its operations and on where the stores are. Code that a
modern compiler generates for the same expression can differ from it in the last bit.

This code aims to compute the same values as the original: the same positions, collision results, terrain
heights and animation values. So it reproduces the arithmetic of the original instead of leaving the order
and the rounding to the compiler:

- `X87::Rounder` (`src/shared/foundation/X87Precision.h`) reads the precision from the control word once.
  The code computes in `double`, and `r(x)` rounds a result to 24 bits when the control word says so.
  `r.full(x)` does the same with the exponent range of the x87. `X87::Ext` is a register value whose
  operators round by themselves.
- `X87::Instr::fsin`, `fcos`, `fptan`, `fpatan` and others (`X87Instructions.h`) execute the x87
  instruction itself, because the functions of the C library differ from the instructions in the last
  bits. Longer sequences are in `X87ClientSequences.h` and in `src/client/x87/ClientX87.h`. They are
  assembly routines for `ml64`; the 32-bit client on the branch `original` has them as inline assembly
  (see [x64.md](x64.md)).
- `FloatingPointUnit` selects 24 bits at start-up and applies the control word again every frame. Library
  code only reads the control word and never sets the precision. The same functions therefore also work at
  53 bits, which is what a test program gets when it does not install `FloatingPointUnit`.

An example from `src/shared/math/Plane.cpp`. The signed distance of a point to a plane is written three
times, with three operand orders, because the original evaluates it in three orders in different
functions. This is one of them:

    // ((p.x*nx + nz*p.z) + ny*p.y) + d
    const X87::Rounder r;
    return r.full(r.full(r.full(r.full(d(p.x) * n.x) + r.full(d(n.z) * p.z)) + r.full(d(n.y) * p.y)) + pd);

What this means for a change:

- Do not reorder or re-associate operands, do not fold constants, and do not merge helpers that differ
  only in operand order.
- Do not remove a rounding call or a conversion to `float`, and do not change a `double` temporary into a
  `float` or the reverse.
- Do not replace `X87::Instr::fsin` by `std::sin`. Do not change the instruction sequence of a routine in
  an `_x64.asm` file.
- Do not respell a floating point literal.

A rewrite that is mathematically the same can still change the last bit of a result. If you are not sure
whether a piece of arithmetic is of this kind, look for `X87::Rounder`, `X87::Ext` or `X87::Instr` in the
function. If one of them is there, leave the expression as it is.

Memory layout is treated in a similar way. Many classes keep the member order and the order of the virtual
functions of the original, and static asserts state sizes and offsets (`LayoutAssert.h`).
`SWG_ORIGINAL_LAYOUT` states a layout of the 32-bit original; it is compiled out in the 64-bit client.
`SWG_PORTABLE_LAYOUT` states a layout that every build must have, such as data in files, on the network or
on the graphics card. When one of them fails, fix the code and not the assert.

## Original addresses in the code

Some hexadecimal numbers in the code are addresses of functions or data in the original client of 2005
(`SwgClient_r.exe`, and `s207_r.dll` for the graphics plugin). They link the reconstruction back to the
original program, so that a reader who has the original can find the function a piece of code corresponds
to. They appear in three ways:

- as keys of a few tables, for example the install steps of `CuiManagerManager`, the command functions of
  `CommandCppFuncs` and the constructors that `ClientObjectFactory` knows;
- as a suffix of a few identifiers, for example `rotateL2P_4361f0`;
- in some `UNIMPLEMENTED` log lines, which name the address of the original function that is missing.

Most of them are only identifiers. Keep them when you change the code, and use the keys that are already in
a table when you add a handler.

## The log and missing code

`Log::write` writes to the client log. The log is the first place to look when something goes wrong. It
records the configuration that was loaded, the archives that were mounted, the device that was created,
the state of every optional improvement, and each step of the shutdown.

Not every code path of the original is present. A path that is missing logs a line that contains
`UNIMPLEMENTED` and continues as described under "Defaults" above. Search the log for that word when a
feature does nothing.
