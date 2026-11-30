# The renderer: Direct3D 9, or Vulkan through DXVK

The client has one renderer: the graphics plugin `recon_s207_r.dll`, which draws with Direct3D 9 calls (see
"The graphics plugin" in [architecture.md](architecture.md)). What can be chosen is the library that
implements Direct3D 9 underneath the plugin:

- **Direct3D 9**: the `d3d9.dll` of Windows.
- **Vulkan**: the `d3d9.dll` of [DXVK](https://github.com/doitsujin/dxvk), an implementation of Direct3D 9
  on top of Vulkan. The plugin makes exactly the same calls; they go to another library.

DXVK is a separate open-source project (zlib/libpng licence). This repository includes the 64-bit
`d3d9.dll` of DXVK 3.2, unmodified, in `third_party/dxvk` ([its README](../third_party/dxvk/README.md)
names the release and the checksums). It is not built from source here. The x64 build copies it into
`bin\dxvk`, and the packaging script `scripts\build\Package.ps1` puts it into the x64 package, so the
Vulkan path needs no download.

The CMake option `SWG_VULKAN` (ON by default) builds the choice. It compiles no Vulkan code and needs no
Vulkan SDK. The 32-bit client on the branch `original` has no Vulkan choice; it always uses Direct3D 9.

## Contents

- [How the choice is made](#how-the-choice-is-made)
- [Where the DXVK library must be placed](#where-the-dxvk-library-must-be-placed)
- [The automatic fallback](#the-automatic-fallback)
- [The log lines](#the-log-lines)
- [The choice in the setup program](#the-choice-in-the-setup-program)
- [Notes for developers](#notes-for-developers)

## How the choice is made

The key is `renderer` in the section `[ClientImprovements]` of the client configuration:

    [ClientImprovements]
        renderer=vulkan

It can also be given for one run on the command line:

    SwgClient_r.exe --client <dir> -s ClientImprovements renderer=d3d9

| Configuration | Result |
|---------------|--------|
| `renderer=d3d9` | Direct3D 9. |
| `renderer=vulkan` or `renderer=dxvk` | Vulkan through DXVK, with the fallback described below. |
| The key is absent | Vulkan through DXVK, with the fallback. This is the default. |
| Any other word, a number, or `true` | Direct3D 9, and a log line says the value was not understood. |
| `[ClientImprovements] enabled=0` | Direct3D 9. The key is not read and nothing is logged about it. |

The words `vulkan` and `dxvk` mean the same. Upper and lower case do not matter.

The plugin reads the word from `swgemu.cfg` in the working directory, with the files that it includes, and
then from the `-s` overrides of the command line. This is the order in which the client itself reads its
configuration, so the last definition decides.

The default "Vulkan when the key is absent" applies to the client only: to a process whose executable name
starts with `SwgClient` (but not `SwgClientSetup`) or with `SWGEmu`. Any other program that loads the
plugin, such as a test program, gets Direct3D 9 unless the environment variable
`SWG_RECON_PLUGIN_RENDERER` is set to `vulkan`. That variable is read only when `renderer` is not set.

## Where the DXVK library must be placed

The plugin looks for DXVK in exactly one place:

1. the file named by the environment variable `SWG_DXVK_DLL`, when it is set;
2. otherwise `dxvk\d3d9.dll` in the folder of the client executable: `<client>\dxvk\d3d9.dll`, where
   `<client>` is the folder that holds `SwgClient_r.exe`.

A build and a package already have it there: the x64 build copies `third_party/dxvk/d3d9.dll` and its
licence into `bin\dxvk` (the CMake target `swg_ship_dxvk`, which `SwgClient` depends on), and the x64
package contains `dxvk\d3d9.dll` and `dxvk\LICENSE.txt`. When you copy the client somewhere by hand, copy
the `dxvk` folder with it.

To use another DXVK release, replace `dxvk\d3d9.dll` beside the client with that release's 64-bit
`d3d9.dll` (a 32-bit file does not load in the 64-bit client), or name the file with `SWG_DXVK_DLL`. To
update the copy in the repository, follow [third_party/dxvk/README.md](../third_party/dxvk/README.md).

Do not copy DXVK's `d3d9.dll` directly beside `SwgClient_r.exe`. Windows searches the folder of the
executable first, so the file would replace the Direct3D 9 of Windows for the whole process there,
including the `renderer=d3d9` choice and the fallback. For that reason the plugin loads the DXVK library by
its full path: the `d3d9.dll` of Windows stays loaded and stays the one that Direct3D 9 and every fallback
use.

The machine also needs a graphics driver with Vulkan support. Which Vulkan version is required depends on
the DXVK release; see the DXVK documentation.

## The automatic fallback

When Vulkan was asked for (by the key or by default) and cannot be used, the client continues on the
Direct3D 9 of Windows in the same run. It does not stop and it does not ask. The cases:

- the DXVK file does not exist or cannot be loaded (for example a 32-bit file, or no Vulkan driver);
- the file is not a Direct3D 9 library (it has no `Direct3DCreate9` or `Direct3DCreate9Ex` export);
- the create call of DXVK fails or returns no object;
- DXVK reports no adapter, which means it found no Vulkan device that it can use;
- the device search of the plugin finds no usable device on DXVK.

After a fallback DXVK is not tried again in that run. The fallback covers the start only, up to the first
frame. A device that fails later, while the game runs, has no automatic way back; set `renderer=d3d9` in
that case.

Because of the fallback, a client on a machine without a Vulkan driver, or without the `dxvk` folder,
simply runs on Direct3D 9 and logs the reason once. Nothing has to be configured to get Direct3D 9 there.

## The log lines

The plugin writes what it decided into the client log (`SwgClient_recon.log`). Every line about the
renderer choice contains this text:

    Direct3d9 [ClientImprovements] renderer:

After that text comes one of the following. First, what the configuration asks for:

| Text | Meaning |
|------|---------|
| `vulkan (the default: [ClientImprovements] renderer is not set)` | Vulkan by default. |
| `vulkan (swgemu.cfg)` | Vulkan by the key. |
| `d3d9 (swgemu.cfg)` | Direct3D 9 by the key. |
| `'<word>' (swgemu.cfg) is not d3d9 / vulkan: Direct3D 9` | The key holds an unknown word. |
| `the value is a number or true, not d3d9 / vulkan: Direct3D 9` | The key holds a number or `true`. |

The brackets name where the configuration came from. They read `swgemu.cfg and the command line` when the
command line has `-s` overrides.

Then, what happened when the DXVK library was loaded:

| Text | Meaning |
|------|---------|
| `vulkan: DXVK loaded from <path>` | The DXVK library was found and loaded. |
| `vulkan: <reason>: Direct3D 9` | The fallback happened; `<reason>` says why. |

An example of a reason is `<path> could not be loaded (error <n>; DXVK's x64 d3d9.dll belongs there)`.

Finally, when the device exists:

| Text | Meaning |
|------|---------|
| `in use: Vulkan (DXVK, <path>) on <adapter> (driver <version>)` | The device runs on DXVK. |
| `in use: Direct3D 9 on <adapter> (driver <version>)` | The device runs on the Direct3D 9 of Windows. |

After a fallback the second line ends with the reason instead:
`(driver <version>; fell back from Vulkan: <reason>)`.

The `in use:` line is the one to look for. It is written once the device exists and names the renderer that
really draws. On DXVK the adapter and the driver version are those of the Vulkan device, as DXVK reports
them. A crash report carries the same text in a line that starts with `Renderer:`.

With `[ClientImprovements] enabled=0` none of these lines is written.

## The choice in the setup program

`SwgClientSetup_r.exe` has a renderer choice on its Graphics page: two radio buttons, **Direct3D 9** and
**Vulkan (DXVK)**. A setup program built with `SWG_VULKAN=OFF` does not have it.

- The setup program checks two things without creating a device: that the Vulkan loader `vulkan-1.dll`
  can be loaded, which means a Vulkan driver is installed, and that the DXVK library exists at the place
  the client would load it from. That place is `SWG_DXVK_DLL`, or `dxvk\d3d9.dll` beside the setup program,
  which sits beside the client.
- When one of the two is missing, the Vulkan button is greyed out and the note under it says which:
  `Vulkan is not available: no Vulkan driver is installed (vulkan-1.dll).` or
  `Vulkan is not available: the DXVK library dxvk\d3d9.dll is missing beside the client.` The Information
  page shows the two findings in the rows "Vulkan Driver" and "DXVK Library".
- On saving, the setup program writes `renderer=vulkan` or `renderer=d3d9` under `[ClientImprovements]`
  into `options.cfg`. The client sees it when its `swgemu.cfg` includes `options.cfg`.
- It writes the key only once a choice exists: the file already had the key, or you changed the selection.
  An untouched default writes nothing, so the default of the client and its fallback keep deciding. For the
  same reason a machine where Vulkan is not available shows Direct3D 9 selected but does not write
  `renderer=d3d9`. If a Vulkan driver and DXVK are installed later, the client uses them without another
  visit to the setup program.

## Notes for developers

- The code is in `src/client/graphics/Direct3d9`. `Direct3d9Renderer.cpp` holds the choice, the loading of
  DXVK, the fallback and the log lines. `Direct3d9Factory.h` describes the one place of the plugin that
  creates Direct3D objects. The check of the setup program is
  `src/game/client/application/SwgClientSetup/RendererChoice.cpp`.
- The plugin receives only `ConfigFile::getKeyBool` and `getKeyInt` from the executable, and both read a
  word as 0. That is why the plugin reads the word of `renderer` from the configuration files itself.
- The Direct3D 9Ex device and the other plugin improvements (see [improvements.md](improvements.md)) are
  used on both libraries: the plugin asks DXVK for a 9Ex object when it would ask Windows for one.
- No test in this repository loads DXVK. When you change this code, run the client by hand with and
  without the `dxvk` folder and read the `in use:` line of the log in both cases.
