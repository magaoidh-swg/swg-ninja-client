# Architecture

This document describes how the client is put together: where the code lives, what the main libraries do,
how the program starts, runs a frame and shuts down, and how the libraries call each other. It is written
for a developer who is about to read or change the code.

The project is a reconstruction of the Star Wars Galaxies Pre-CU Windows client (April 2005) in C++17. It is
a 32-bit Windows program built with MSVC. It contains no game content: at run time it reads the archives,
the configuration and a few third-party DLLs of a game installation that the user supplies. See
[../README.md](../README.md) for the overview, [building.md](building.md) for the build and
[configuration.md](configuration.md) for the configuration keys.

Contents:

- [Source layout](#source-layout)
- [Libraries](#libraries)
- [Start-up](#start-up)
- [The main loop](#the-main-loop)
- [Shutdown](#shutdown)
- [Configuration files](#configuration-files)
- [The file system](#the-file-system)
- [The graphics plugin](#the-graphics-plugin)
- [The user interface](#the-user-interface)
- [The network layer](#the-network-layer)
- [Host, Externals and Services interfaces](#host-externals-and-services-interfaces)
- [Numeric precision](#numeric-precision)
- [Original addresses in the code](#original-addresses-in-the-code)

## Source layout

- `src/shared/` holds the libraries that do not depend on graphics, sound or input: foundation, files, math,
  objects, network and game data.
- `src/client/` holds the client libraries: graphics, appearances, animation, particles, terrain, audio,
  input, game objects and the user interface.
- `src/game/client/application/SwgClient/` is the executable `SwgClient_r.exe`: `WinMain`, the command line,
  and the code that binds the libraries together.
- `src/game/client/application/SwgClientSetup/` is the executable `SwgClientSetup_r.exe`, a separate
  options editor and launcher.
- `third_party/libjpeg-6b/` is the IJG JPEG library. The graphics plugin uses it to write JPEG screenshots.
- `tests/` holds the tests, one directory per area or per group of related tests. Every test is registered
  with CTest. Some directories and test names carry a short id such as `w17_01`; treat it as part of the
  name.
- `scripts/setup/` and `scripts/build/` are PowerShell scripts that prepare the tool chain, configure,
  build, run and test.
- `CMakeLists.txt` and `CMakePresets.json` are the top-level build.

The directory names under `src/shared` and `src/client` follow the library names of the original engine:
`src/shared/foundation` is "sharedFoundation", `src/client/graphics` is "clientGraphics", and so on. Comments
use those names.

Three conventions of the build are worth knowing before reading code:

- Almost every library is a static CMake library whose target name starts with `swg_shared_` or
  `swg_client_`. A directory often holds several of them (`src/client/game` alone has more than forty).
  The only DLL of the product is the graphics plugin.
- A library publishes its own directory as a public include directory, and headers are included by file
  name alone (`#include "ConfigFile.h"`). A header name therefore has to be unique among the libraries
  that a target sees. The few exceptions use a one-directory prefix, for example
  `#include "clientGraphics/Graphics.h"`.
- The order of the `add_subdirectory` lines in the top-level `CMakeLists.txt` is the dependency order: a
  library is added after everything it links.

## Libraries

The lists below name the main libraries and some of their classes. They are not complete; the
`CMakeLists.txt` of each directory lists its source files.

### `src/shared`

- `foundation`: `Crc`, `CrcString`, `MemoryBlockManager`, `Clock`, `Os` (the window and the message pump),
  `ExitChain`, `Fatal`, `FloatingPointUnit`, `Watcher`, `NetworkId`, `MessageQueue`,
  `SetupSharedFoundation`.
- `memory`: `MemoryManager` with its byte counters and memory limit, and the counting `operator new`.
- `debug`: `Log`, the log file of the client.
- `diagnostics`, `log`, `crashReport`: `Report`, `DebugFlags`, the profiler, `LogManager` and its observers,
  and `CrashCapture`, the crash handler that writes crash reports.
- `config`: `ConfigFile`, the `.cfg` parser the client uses.
- `file`, `sharedFile`: TRE archives, the search-path file system (`TreeFile`), the IFF reader (`Iff`) and
  the asynchronous loader. See [The file system](#the-file-system).
- `math`, `random`: `Vector`, `Transform`, `Quaternion`, `Plane`, `Sphere`, splines, palettes, the random
  number generator.
- `collision`, `pathfinding`: extents, collision meshes, floors, the collision world, path graphs.
- `object`, `objectTemplate`, `container`, `objectDynamics`: `Object`, `Appearance` and its template list,
  `Controller`, cells and portals, the alter scheduler, object templates, slots, dynamics.
- `customization`, `customizationData`: the customization variables of objects (palette colours, ranged
  integers).
- `utility`: data tables (`DataTable`, `DataTableManager`), the option managers, the world snapshot reader.
- `terrain`: the procedural terrain generator and the shared terrain appearance.
- `unicode`, `localization`: wide strings (`Unicode::String`), `StringId`, the `.stf` string tables.
- `network`, `messageDispatch`, `autoDelta`: the UDP session protocol, connections, message classes,
  message dispatch, and the delta-synchronised variables of game objects.
- `ioWin`, `inputMap`: the window stack that receives input events and draws (`IoWinManager`), and the
  mapping from keys to commands.
- `game`, `skillSystem`, `lotManager`, `commandParser`: shared game data (object template classes,
  resources, ships, space, skills, building lots) and the text command parser.
- `image`, `regex`, `thread`, `commandLine`: smaller services.
- `xml`: the XML tree classes. No XML parser is included; a request for an XML document is reported in
  the log as `UNIMPLEMENTED`.
- `runtimeProbe`: a periodic performance line in the log (frame time, memory, handle and object counts).

### `src/client`

- `graphics`: `Graphics` (the exe side of the renderer), textures, vertex and index buffers, shaders, the
  render world, and the Direct3D 9 plugin.
- `object`, `objectSpecial`: mesh, detail-level and component appearances, special appearances (beams,
  ribbons, markers, sprites) and shadows.
- `appearance`: a second, independent set of loaders for the static appearance files, in the namespace
  `swg_empirical`. It is built as a library of its own and is not linked into the executable.
- `skeletalAnimation`, `animation`: skeletons, skinned meshes, animation state graphs and controllers,
  playback scripts.
- `particle`: particle effect templates and their run time.
- `terrain`, `flora`, `water`, `environment`: the client terrain appearance, flora, water, the sky and the
  lighting of the environment.
- `textureRenderer`, `blueprintTextureRenderer`: textures that are composed at run time.
- `audio`: sounds and music on the Miles Sound System (`Mss32.dll` of the game installation).
- `directInput`: keyboard, mouse and joystick input through DirectInput.
- `game`: the game itself. `Game`, the scenes, `GameNetwork`, the client object classes, cameras, combat,
  crafting, ships, the player controller, and many managers.
- `ui`, `uiData`, `uiMenu`: the widget library (`UI*` classes) and its loader.
- `userInterface`: the bridge between the widget library and the engine (`CuiManager`, `CuiMediator`,
  `CuiIoWin`, `CuiLayer`).
- `cuiGame`, `cuiWidgets`, `cuiWidgets3d`: UI managers that are tied to the game (chat, combat, settings,
  system messages), and widgets that draw 3D objects or the radar.
- `swgUserInterface`: the screens (`SwgCui*` classes): login, character creation, HUD, inventory, chat,
  crafting, map, options and the rest.

## Start-up

`WinMain` is in `src/game/client/application/SwgClient/ClientMain.cpp`. The sequence is long but linear, and
the file is the reference for it. In outline:

1. `ClientMemoryLimit::install` sets the limit of the `MemoryManager` from the environment variable
   `SWGCLIENT_MEMORY_SIZE_MB` or from the physical memory of the machine.
2. The command line is parsed (`CommandLine.h` lists every option). The automated modes (`--smoke`,
   `--world-replay`, `--space-flight`, `--crash-test`) switch off modal dialogs and real input devices.
3. The log is opened: `SwgClient_recon.log` next to the executable, or the file given with `--log-file`. The
   log of the previous run is kept as `<log>.previous`. `stderr` is redirected into the log. `CrashCapture`
   installs the unhandled-exception filter; crash reports are written next to the log.
4. The working directory becomes the directory given with `--client`, or stays the current directory. This
   is the game installation: relative paths from here on (`swgemu.cfg`, the archives, `profiles/`,
   `dpvs.dll`) are resolved against it.
5. `swgemu.cfg` is loaded, then every `-s <Section> <key=value>` override of the command line. The program
   stops with exit code 3 when the file cannot be opened.
6. `SetupSharedFoundation::install` creates the application window through `Os`, starts the clock (with a
   limit of 30 frames a second for an interactive run), and installs the exit chain and the floating-point
   control (see [Numeric precision](#numeric-precision)). `Report` and `SetupSharedDebug` follow.
7. The file system is mounted from the `[SharedFile] searchTree_*` keys. The program stops with exit code 4
   when no archive could be mounted or a known small file cannot be read through it.
8. The shared libraries are installed in this order: math, utility (option managers, data tables), random,
   log, object, game, terrain, XML, pathfinding.
9. Audio: `Mss32.dll` is bound unless `[ClientAudio] disableMiles` is set. When the DLL or one of its
   exports is missing, the client runs without sound.
10. Graphics: `ClientGraphicsSetup` binds the host services and `Graphics::install` loads the plugin. The
    program stops with exit code 6 when this fails.
11. Input and the client libraries: `IoWinManager`, DirectInput, `SetupClientObject`, animation, skeletal
    animation, texture renderers, particles, `ConfigClientGame`.
12. `SetupClientGame::install` installs the object and world systems, and `CuiRuntime::install` installs the
    user interface and shows the first screen.
13. `CuiRuntime::run` calls `Game::install` and enters the main loop.

Many libraries have a `SetupXxx::install` function, and several take a `Data` structure that the caller
fills first (`SetupSharedFoundation::Data`, `SetupSharedObjectCore::Data`, `SetupClientGame::Data`). The
values that `WinMain` puts into these structures are part of the behaviour of the client; they are set in
`ClientMain.cpp` and `ClientFoundationData.h`.

The exit codes of the process are: 0 success, 2 command line, 3 configuration, 4 file system, 5 window,
6 graphics, 7 failure at run time.

Besides the normal start there are test modes that share this start-up: `--debug-scene` (a free camera and
no UI; its small frame loop is in `ClientMain.cpp` itself), `--smoke <frames>` (run a number of frames and
exit), `--world-replay <capture>` and `--space-flight <zone>` (offline scenes without a server). They exist
for the tests and are described in `CommandLine.h`.

A run can have a private working directory, the profile root (`ProfileRoot.h`). With `--profile-root <dir>`
the client copies the small top-level files and the sub-directories of the installation (not the archives,
not `profiles/`) into that directory and uses it as the working directory and as the place of the log; the
archives are still read from the installation. An automated run that is given `--client` creates such a
directory by itself under the temporary directory and removes it after a successful run, so a test never
writes into the installation.

## The main loop

The loop is `Game::runGameLoopOnce` in `src/client/game/core/Game.cpp`. `CuiRuntime::run` calls it until
`Game::isDone()` is true. One call is one frame:

1. `Os::update`: re-applies the floating-point control word, pumps the Windows messages and updates the
   clock. When it returns false the window was closed, and the loop ends after step 2.
2. Housekeeping: the memory-limit garbage collection of the template caches, the scene clean-up timer, and
   the callbacks of the asynchronous loader.
3. `GameScheduler::alter`, then the `inputUpdate` hook (`DirectInput::update`), which turns device state
   into events on the `IoWinManager` queue.
4. `GameNetwork::update`, every 0.05 seconds of frame time: sockets are read and incoming messages are
   dispatched.
5. Small per-frame managers: the command queue, object attributes, waypoints, draft schematics. Then the
   `beforeScene` hook.
6. `IoWinManager::processEvents`: every queued event is offered to the windows on the stack, from the top
   down, until one of them blocks it. The scene updates the world here.
7. The `uiUpdate` hook (`CuiManager::update`), then effects, audio and texture baking.
8. Drawing: `Graphics::update`, `Graphics::beginScene`, `IoWinManager::draw`, `Graphics::endScene`, the
   `afterDraw` hook, `Graphics::present`. Objects may not be deleted while the frame is drawn.
9. `AppearanceTemplateList::update`, the network statistics, and `Clock::limitFrameRate`.

Two structures carry the frame:

- The `IoWinManager` stack. An `IoWin` is an object that receives events and can draw. The scene is an
  `IoWin`: `Scene` derives from `IoWin`, `NetworkScene` from `Scene`, and `GroundScene` from `NetworkScene`.
  `GroundScene` is used for the ground and for space. The user interface is another `IoWin` (`CuiIoWin`) on
  top of the scene, so it sees input first.
- `Game::Hooks`. `Game` lives in a library that does not link DirectInput or the user interface. The steps
  that belong to them (`inputUpdate`, `beforeScene`, `uiUpdate`, `afterDraw`, `disconnectFromCluster`) are
  function pointers that the application sets. A null hook is skipped.

`Game::setScene` changes the scene. A scene is created when the server sends the scene start message (see
[The network layer](#the-network-layer)), and `Game` announces the change to listeners.

## Shutdown

Shutdown is driven by the exit chain (`src/shared/foundation/ExitChain.h`). A system that installs itself
registers its `remove` function with `ExitChain::add`. `ExitChain::run` calls the registered functions in
order of priority, highest first; entries of equal priority run in the reverse order of their registration.
Systems therefore go away in the reverse order of the start-up without any central list.

At the end of `clientMain` the sequence is:

1. `CuiRuntime::shutdown` quits the scene, closes the network connections and removes the user interface.
2. `SetupSharedFoundation::remove` runs the exit chain. This removes the game, the client libraries,
   graphics (the plugin is released here) and the shared libraries.
3. The file system and the configuration are released, and the log is closed.

`Fatal` (in `src/shared/foundation/Fatal.h`) reports an unrecoverable error and ends the program. During a
fatal exit the chain runs only the entries that were registered with the `always` flag.

A new system should follow the same pattern: an `install` function that registers `remove` with the exit
chain, and no reliance on the order of static destructors.

## Configuration files

The client reads its configuration from `swgemu.cfg` in the game installation. The parser is `ConfigFile`
in `src/shared/config`. The format is line based:

```
# a comment (';' also starts a comment line)
.include "other.cfg"

[ClientGraphics]
    screenWidth=1024
    windowed=1
```

- `[Section]` selects a section and `key=value` adds a value to it. A value may be quoted.
- `.include "file"` reads another file. The path is relative to the directory of the including file. A
  missing include is not an error; it is recorded and written to the log.
- A key may occur more than once, and all values are kept. `getKeyInt(section, key, index, default)` and its
  `Bool`, `Float` and `String` siblings return the value with the given index, where index 0 is the value
  that was defined last. `getValues` returns all of them in the order of definition.
- Section and key names are matched without regard to case.
- Booleans accept `true`, `yes`, `on`, `false`, `no`, `off` and numbers.
- `-s <Section> <key=value>` on the command line is parsed as one more piece of configuration after the
  file, so it wins.

Most code does not read the `ConfigFile` wherever it likes. A library has a `ConfigXxx` class
(`ConfigClientGraphics`, `ConfigClientGame`, `ConfigSharedTerrain`, and others) that reads its keys once,
during its `install`, with the defaults written next to the read. To find out what a key does and what its
default is, search for the key name; the read is in one of these classes, in a `Setup` function or in
`ClientMain.cpp`. [configuration.md](configuration.md) lists the keys a user normally sets.

Options that the user changes in the options window are a second mechanism. A library registers a variable
with an option manager (`LocalMachineOptionManager::registerOption(variable, section, name)`); the manager
assigns the saved value at registration and writes all registered values back when the options are saved.
The machine options are stored in `swgemu_machineoptions.iff` in the working directory. Files that belong
to one character (the input scheme, the user interface settings, notes) are stored under `profiles/`.

There is a second class, `BoundConfigFile` in `src/shared/residual`, which follows the original parser
closely (for example, it resolves includes against the current directory and matches section names with
regard to case). The client application uses `ConfigFile`.

## The file system

Game content is stored in TRE archives. `TreeFile` (`src/shared/file/TreeFile.h`) opens them and presents
one tree of files:

- Every `[SharedFile] searchTree_<sku>_<priority>=<archive>` key of the configuration mounts one archive.
  When two archives contain the same path, the archive with the higher priority wins.
- Loose files under the working directory are looked up before the archives.
- A file is addressed by a relative path with forward slashes, for example
  `appearance/defaultappearance.msh`.

Most content files are IFF files: nested, tagged blocks read with `Iff`. Libraries do not hold a `TreeFile`
of their own. The application creates one in `clientMain` and hands it to the libraries through small
reader functions and service interfaces (`IffSource::setTreeFile`, `AsynchronousLoaderTreeFile::install`,
`AudioServices::setFileSystem`, `InputMap::setFileReader`, and others).

There are two file libraries, and both define classes named `TreeFile` and `Iff`: `src/shared/file` (target
`swg_shared_file`) and `src/shared/sharedFile` (target `swg_shared_file_bound`). The `TreeFile` that the
application creates and hands out is the one of `src/shared/file`. The second library follows the classes of
the original more closely. The two must never be linked into the same target, so check which one a library
links before you include `TreeFile.h` or `Iff.h`.

## The graphics plugin

As in the original client, the executable contains no Direct3D code. Rendering is split in two:

- The exe side is the `Graphics` class in `src/client/graphics/core/clientGraphics`. It is a static class
  that forwards the device calls to a table of function pointers.
- The plugin is `recon_s207_r.dll`, built from `src/client/graphics/Direct3d9`. It implements the table on
  Direct3D 9 with vertex and pixel shaders.

The interface between them is in `src/client/graphics/ClientGraphics`:

- `GraphicsApi.h` declares `Gl_api`, a structure of 104 `__cdecl` function pointers, and `Gl_install`, the
  structure the exe passes to the plugin at installation (window, size, bit depths, windowed mode).
  `GlApiSlots.inc` is the list of slots; the order of that list is the binary interface, and static
  assertions check every offset. Do not reorder it.
- `Graphics::install` formats the plugin file name from `[ClientGraphics] rasterMajor`, loads the DLL, calls
  its export `GetApi`, and then calls `verify` and `install` through the table. Only the plugin for
  `rasterMajor=7` is built, so that value has to be configured; the default of the code is 5.
- The plugin calls back into the executable for logging, configuration reads, memory and files. These
  services are exported from the executable under fixed decorated names (`DllExportAbi.cpp`,
  `DllExport.cpp`), and the plugin resolves them with `GetProcAddress` on the host module.
- A slot that is not implemented points to a stub that logs `UNIMPLEMENTED` with its name once. The log
  line `Graphics: device created` at start-up reports how many slots are implemented.

Both modules link the C runtime statically, each with its own copy. The interface passes no object that
is owned by a C runtime across the boundary; keep it that way when you change it.

Three more facts about rendering:

- Visibility culling uses the third-party library `dpvs.dll` of the game installation
  (`src/client/graphics/dpvs`). `RenderWorld::install` fails without it.
- Vertex programs written in shader assembly are assembled by the plugin's own assembler
  (`ShaderAssembler.cpp`). Vertex programs written in HLSL are compiled with the shader compiler inside the
  installation's own `s207_r.dll`, which the plugin loads on first use and accepts only when it is the
  expected build of that file. When it is not available, such a program cannot be created and the plugin
  reports a fatal error.
- Tests do not need a display adapter to run code that draws: `Graphics::installApi` accepts any `Gl_api`
  table, and `tests/common/StubGraphicsApi.h` provides one that records the calls.

## The user interface

The user interface has four layers.

1. **The widget library** (`src/client/ui`, `uiData`, `uiMenu`). `UIBaseObject` is the base of every object;
   `UIWidget`, `UIPage`, `UIButton`, `UIText` and the others derive from it. Objects have named properties
   that are set from text. The library knows nothing about the game or about Direct3D; it draws through an
   abstract `UICanvas`.
2. **The page files.** The layout of every screen is data in the game installation: `ui/ui_root.ui` and the
   files it includes. `UILoader` reads this text and creates one object for each tag, with a factory that is
   registered for the tag name. Libraries add their own tags through `UILoaderSetup::registerExtension`
   (the 3D object viewers and the radar are added this way).
3. **The bridge** (`src/client/userInterface`). `CuiManager::install` creates the `UIManager`, loads the root
   page, and installs `CuiLayer`, which implements the canvases on `Graphics`. `CuiIoWin` feeds input events
   to the widget library and draws it. `CuiManager::update` and `CuiManager::render` run once a frame.
4. **Mediators and screens.** A `CuiMediator` is the controller of one page: it finds the widgets of its
   page by name, listens to their events and holds the logic of the screen. Every screen class
   (`SwgCui...`, in `src/client/swgUserInterface`) derives from it. `CuiMediatorFactory` maps a screen name
   to a constructor and a page path; `CuiMediatorFactory::activate(name)` creates the mediator on first use
   and shows its page. `SwgCuiMediatorFactorySetup` makes the registrations; the list is in
   `SwgCuiMediatorRegistrations.cpp`.

Managers that are not screens (chat, system messages, settings and others, about forty in all) are
installed, updated and removed by `CuiManagerManager` in a fixed order, because they depend on each other.
The order is three tables of steps in `CuiManagerManager.cpp`. Each step is identified by a fixed numeric
key; the key is the address the step's function has in the original client and is used only as an
identifier. A library plugs its manager in with `CuiManagerManager::setHandler(phase, key, function)`. Use
the keys that are in the tables. A step that is reached without a handler is logged once as
`UNIMPLEMENTED`.

A screen does not call the game directly. It calls a host interface (see
[Host, Externals and Services interfaces](#host-externals-and-services-interfaces)), and the application
connects the hosts to the game in `CuiRuntime::install`.

## The network layer

The client talks to a login server and then to a connection server of a cluster. Both use the same UDP
session protocol. The layers, from the bottom:

- **Session protocol** (`src/shared/network/UdpLibrary`). `UdpManager` owns the socket. `UdpConnection` is
  one session: the connect handshake, CRC, encryption, compression, the unreliable and reliable channels,
  keep-alive and time-outs.
- **Connection** (`src/shared/network/connection`). `Connection`, `Service` and `NetworkHandler` add deferred
  sends and statistics, and read the `[SharedNetwork]` configuration.
- **Serialisation** (`src/shared/network/archive`, `src/shared/autoDelta`). `Archive::ByteStream` and the
  `get` and `put` functions for each type. `AutoDeltaByteStream` and the `AutoDelta*` containers carry the
  baselines and deltas of game objects.
- **Messages** (`src/shared/network/networkMessages`, `src/shared/network/messages`). One class per message,
  derived from `GameNetworkMessage`. A packed message is a member count, a type and the members; the type is
  the CRC of the message name.
- **Dispatch** (`src/shared/messageDispatch`). `Emitter` and `Receiver` deliver a message to the objects
  that connected to its type. `Transceiver` is the typed variant used for events inside the client.
- **Hub** (`src/client/game/gameNetwork`). `GameNetwork` owns the `LoginConnection` and the
  `ConnectionServerConnection`, keeps the login token and the cluster state, and is the one place other code
  sends through (`GameNetwork::send`).

The flow of a session:

1. The login screen connects to the login server through `GameNetwork::connectLoginServer`. The address
   comes from the `[ClientGame]` keys `loginServerAddress0` and `loginServerPort0` (more servers can be
   listed with the next numbers), or from `loginServerAddress` and `loginServerPort`. The client sends the
   credentials (`LoginClientId`) and receives a token (`LoginClientToken`), the cluster list
   (`LoginEnumCluster`) and the character list (`EnumerateCharacterId`).
2. When the player picks a character, `GameNetwork::connectConnectionServer` opens the second connection and
   the client selects the character (`SelectCharacter`).
3. The server sends the scene start message (`CmdStartScene`). `GameNetwork` asks its hooks to create a
   `GroundScene` for the named terrain, and `Game::setScene` makes it current.
4. From then on the server sends object messages: create, baselines (the full state of one part of an
   object), deltas (changes), containment, transforms, destroy, and object controller messages (commands
   and events addressed to one object). `GameMessageRouter` routes the object stream through
   `MessageDispatch` to its consumer in the scene, and managers connect to the message types they handle.
   The client object classes in `src/client/game/object` unpack baselines and deltas into their `AutoDelta`
   members.
5. The other direction uses the same hub: the command queue (`ClientCommandQueue`), the player controller
   and the screens build messages and send them with `GameNetwork::send`.

The password is typed into the login page and handed to `GameNetwork`, which keeps the only copy; the copy
is overwritten when the user interface shuts down. A configuration override on the command line whose key
contains `password` or `loginClientID` is not written to the log.

## Host, Externals and Services interfaces

The original program is one executable in which every class can call every other class. This code base is
split into many static libraries, and a library may not include or link a library that is built after it.
Where a class needs something from a later library (a screen needs the player object, the object library
needs the terrain, the audio library needs a file), it calls an interface that it defines itself, and
somebody installs an implementation at start-up. Comments in the code call such an interface a "seam".

The interfaces come in three shapes, and the name usually says which one to expect.

**Externals: a table of function pointers.** Used by the engine and game libraries.

```cpp
namespace ObjectExternals
{
    struct Hooks
    {
        bool (*terrainIsInstalled)();
        void (*terrainPlaceObject)(Object *object, bool alignToTerrain, bool snap);
        // ...
    };
    Hooks &hooks();        // the live table; defaults are installed on first use
    void resetHooks();     // restore every default
}
```

The library calls `ObjectExternals::hooks().terrainPlaceObject(...)`. Examples: `ObjectExternals`,
`ClientObjectExternals`, `ClientWorldExternals`, `GameNetworkExternals`, `CameraExternals`.

**Host: a class with virtual functions.** Used mostly by the screens.

```cpp
namespace ExamineHost
{
    class Host
    {
    public:
        virtual ~Host() {}
        virtual bool isProfanityFiltered();
        virtual void sendGuildRequest(const NetworkId &id);
        // ...
    };
    Host &host();              // the installed host
    void setHost(Host *host);  // null restores the default host
}
```

The functions are not pure: the base class is the default implementation. Examples: `ExamineHost`,
`InventoryHost`, `CuiManagersHost`. Some of these classes carry the `setHost` and `get` functions as static
members instead of namespace functions.

**Services: an object or table that is handed in.** Used where the caller supplies a resource rather than
behaviour: `AudioServices::setFileSystem(AudioFileSystem *)` gives the audio library its files,
`ShaderHost::services()` gives the shader library its loader and the `Graphics` factories,
`CuiIoWin::services()` gives the input window its collaborators. `GraphicsHostServices` and
`ClientObjectHost` are tables of this kind with `get` and `set` functions, and `SwgCuiLoginHost::Services`
is a table of `std::function` members.

The names are a guide, not a guarantee: the header of an interface is short, and it shows which of the
shapes it uses and how an implementation is installed.

The same rules hold for all three:

- **The default is safe and visible.** A default returns a neutral answer (null, false, an empty string) and
  writes one `UNIMPLEMENTED: ...` line to the log the first time it is called. The client keeps running. A
  line of this kind in the log means either that a binding is missing or that the function behind it does
  not exist in this code base.
- **The interface belongs to the caller.** It is declared in the library that needs the service, and it is
  shaped by what that library calls, not by the class that will answer.
- **Production bindings are installed at start-up, by code that may link both sides.** The places are:
  - `src/game/client/application/SwgClient`: `ClientMain.cpp`, `ClientGraphicsSetup.cpp`, `CuiRuntime.cpp`,
    `ClientGameHosts.cpp`, `CreationFlowBindings.cpp`;
  - `src/client/cuiGame/hosts`: `ClientScreenHosts::installAll` installs the hosts of the game screens, one
    file per screen family;
  - `src/client/game/core`: the `*Bindings.cpp` and `*Seams.cpp` files, called from
    `SetupClientGame::install`, from `Game::install` and from the application;
  - the `bindings` and `wiring` directories next to some libraries (`src/client/cuiWidgets3d/bindings`,
    `src/client/game/player/bindings`, `src/client/game/crafting/bindings`, `src/client/terrain/wiring`),
    and other files named `*Bindings.cpp` inside the libraries;
  - helper functions inside an Externals namespace that bind it to a library the owner may link, for example
    `ObjectExternals::installContainerHooks`.
- **Order matters.** A binding has to be installed before the first call. The header of a binding file
  usually states when to call it. `ClientScreenHosts::getDefaultHostNames` returns the screen hosts that are
  still defaults, which is useful when a screen does nothing.

Tests use the same interfaces to isolate a library. A test of a screen derives a class from `Host`,
overrides the functions it cares about, records the calls, and installs it (`RecordingHost` stands for the
test's own class):

```cpp
RecordingHost host;
ExamineHost::setHost(&host);
// ... drive the screen, check what the host recorded ...
ExamineHost::setHost(nullptr);
```

A test of an engine library assigns its own functions to the hook table and calls `resetHooks()` when it is
done. This is why a library can be tested without graphics, a server or a game installation, and it is the
main reason to keep new code behind these interfaces rather than adding a direct call across libraries.

When you add a function to an interface, add the default (neutral answer and one `UNIMPLEMENTED` line), add
the production binding in the same change, and say in a comment which function of the game answers it.

## Numeric precision

Some arithmetic in this code base looks needlessly complicated. It is deliberate.

The original client was compiled to x87 floating-point code, and it runs with the x87 precision control set
to 24 bits. In that mode every intermediate result of an expression is rounded to single precision as it is
computed, and the result of an expression depends on the order in which the compiler chose to evaluate it. A
current compiler does not reproduce this by itself: for the same C++ expression it may use other
instructions, another order of evaluation or another precision for the intermediate results. The difference
is usually in the last bit, but the last bit is enough to change a comparison or the order of a sort. Many
functions here are written with the aim of returning the same bits as the original.

What you will see:

- `X87::Rounder` (`src/shared/foundation/X87Precision.h`). A function computes in `double`, and wraps each
  operation in a rounder: `r(a * b)` rounds the product to 24 bits when the precision control of the thread
  says so, and leaves it alone otherwise. The expression is written in the association order of the original
  code, one operation at a time. `add24`, `mul24`, `div24`, `sqrt24` and `X87::Ext` handle operands that are
  wider than 24 bits, where rounding twice would give another result.
- Fixed evaluation order. A comment such as "x87 evaluation order" next to a line with unusual parentheses,
  for example `(a * x + b * y) + c * z`, means that the grouping is the point. Floating-point addition is
  not associative.
- Helpers that reproduce a particular instruction or library routine: `src/shared/math/Ftol.h` (the
  float-to-integer conversion of the original runtime), `src/shared/terrain/X87.h` (transcendental functions
  executed by the x87 instruction itself, in inline assembly), and the per-library `*Math.h` headers.
- `src/shared/foundation/StlportSort.h`. The original was built with another standard library. Where the
  order of elements with equal keys is visible, the sort algorithm of that library is reproduced instead of
  calling `std::sort` or `std::stable_sort`.

How the process is set up:

- `FloatingPointUnit::install` selects 24-bit precision, and `Os::update` re-applies the control word at the
  start of every frame.
- Library code never sets the precision. `Rounder` only reads the control word, so a function is meant to
  give the result of the original at 24 bits and the plain double-precision result at 53 bits. Unit tests
  that do not install `FloatingPointUnit` run at 53 bits.
- Setting the environment variable `SWG_X87_PC53=1` keeps the client process at 53 bits. This exists for
  investigation; it is not a supported way to play.

Rules for changing such code:

- Do not simplify it. Do not merge operations, reorder terms, replace a `double` intermediate by `float` or
  the other way round, replace a helper by the standard library function, or add a fast-math compiler
  option.
- Do not "fix" a comparison or a sort that looks unstable without reading its comment. Some of them
  reproduce a quirk on purpose.
- If you must change the arithmetic, run the tests of that library; see
  [contributing.md](contributing.md) for how the tests are run.

Not all code is written this way. Code that has no numeric fidelity requirement (the log, the command line,
the test modes, most of the application layer) is ordinary C++.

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
