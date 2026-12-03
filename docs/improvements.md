# The [ClientImprovements] keys

The client contains a number of changes that the original client of 2005 does not have: GPU skinning, a
Direct3D 9Ex device, faster loading, frame rates above 30 and others. They change how fast or how robustly
the client does its work. They are not meant to change the rules of the game. Every one of them is behind a
configuration key and can be turned off; the client then runs the code path without it.

All keys are in the section `[ClientImprovements]` of the client configuration (see
[configuration.md](configuration.md)). Every key is optional. A key that is absent has the default given
below, and the defaults turn every improvement on, except the [visual upgrades](#visual-upgrades), which are
off until you turn them on.

    [ClientImprovements]
        gpuSkinning=0
        frameRateLimit=60

A key can also be given for one run on the command line:

    SwgClient_r.exe --client <dir> -s ClientImprovements gpuSkinning=0

## Contents

- [Turning improvements off](#turning-improvements-off)
- [All keys](#all-keys)
- [Skinning](#skinning)
- [The Direct3D 9Ex device](#the-direct3d-9ex-device)
- [Loading](#loading)
- [The HLSL compiler](#the-hlsl-compiler)
- [Frame rate and timing](#frame-rate-and-timing)
- [Rendering](#rendering)
- [Game objects and collision](#game-objects-and-collision)
- [Visual upgrades](#visual-upgrades)
- [Interface scale](#interface-scale)
- [Notes for developers](#notes-for-developers)

## Turning improvements off

- **All of them:** `enabled=0`. No other key of the section is read then, and the client behaves as if
  none of the improvements existed.
- **One of them:** set its key to `0`. The keys that hold a number or a word have their own "off" value,
  which the table below gives.

At start-up the client writes one line to its log that names what the configuration asks for. With every
default it reads as follows (in the log it is a single line):

    ClientImprovements: enabled=1; gpuSkinning on, d3d9Ex on (flip model on, keep swap chain on,
    no DirectDraw on, retry create on, max frame latency 1), parallelLoading on, boundedCaches on,
    safeTeardown on, frameRateLimit auto, framePacing on, dpiAware on, shaderCache on, fastRendering on,
    smoothPlay on, fastLoadingScreen on, anisotropicFiltering 16, fastAlters on, gpuBatchSkinning on,
    cachedShadowVolumes on, fastAppearances on, fastMessagePump on, fastFpuControl on, fastGroundLoad on,
    fastObjectWork on, fastCollision on, fastCharacterSheet on

The line shows the requested state. An improvement can still fall back while the client runs, for example
when the machine offers no Direct3D 9Ex device. Each improvement logs its own outcome in a later line.

## All keys

"Plugin" in the last column means that the graphics plugin reads the key; the executable reads the others.

| Key | Default | To turn it off | Read by |
|-----|---------|----------------|---------|
| `enabled` | `1` | `enabled=0` (turns everything off) | Both |
| `gpuSkinning` | `1` | `gpuSkinning=0` | Executable |
| `gpuBatchSkinning` | `1` | `gpuBatchSkinning=0` | Executable |
| `d3d9Ex` | `1` | `d3d9Ex=0` | Plugin |
| `d3d9ExFlipModel` | `1` | `d3d9ExFlipModel=0` | Plugin |
| `d3d9ExKeepSwapChain` | `1` | `d3d9ExKeepSwapChain=0` | Plugin |
| `d3d9ExNoDirectDraw` | `1` | `d3d9ExNoDirectDraw=0` | Plugin |
| `d3d9ExRetryCreate` | `1` | `d3d9ExRetryCreate=0` | Plugin |
| `maxFrameLatency` | `1` | `maxFrameLatency=0` (the driver's default) | Plugin |
| `parallelLoading` | `1` | `parallelLoading=0` | Executable |
| `shaderCache` | `1` | `shaderCache=0` | Plugin |
| `hlslInProcess` | `1` | `hlslInProcess=0` (the 32-bit helper compiles) | Plugin |
| `fastLoadingScreen` | `1` | `fastLoadingScreen=0` | Executable |
| `fastLoadingScreenFrameRate` | `240` | `fastLoadingScreen=0` | Executable |
| `fastGroundLoad` | `1` | `fastGroundLoad=0` | Executable |
| `frameRateLimit` | `auto` | `frameRateLimit=30` (the original's limit) | Executable |
| `framePacing` | `1` | `framePacing=0` | Executable |
| `fastMessagePump` | `1` | `fastMessagePump=0` | Executable |
| `fastFpuControl` | `1` | `fastFpuControl=0` | Executable |
| `fastRendering` | `1` | `fastRendering=0` | Plugin |
| `anisotropicFiltering` | `16` | `anisotropicFiltering=0` (or `1`) | Plugin |
| `cachedShadowVolumes` | `1` | `cachedShadowVolumes=0` | Executable |
| `fastAppearances` | `1` | `fastAppearances=0` | Executable |
| `boundedCaches` | `1` | `boundedCaches=0` | Executable |
| `dpiAware` | `1` | `dpiAware=0` | Both |
| `renderer` | absent | `renderer=d3d9` | Plugin |
| `fastAlters` | `1` | `fastAlters=0` | Executable |
| `fastObjectWork` | `1` | `fastObjectWork=0` | Executable |
| `fastCollision` | `1` | `fastCollision=0` | Executable |
| `fastCharacterSheet` | `1` | `fastCharacterSheet=0` | Executable |
| `safeTeardown` | `1` | `safeTeardown=0` | Executable |
| `smoothPlay` | `1` | `smoothPlay=0` | Executable |
| `renderScale` | `100` (off) | `renderScale=100` | Plugin |
| `renderScaleFilter` | `bicubic` | (a word; only used with `renderScale`) | Plugin |
| `msaa` | `1` (off) | `msaa=1` | Plugin |
| `msaaAlphaToCoverage` | `0` | `msaaAlphaToCoverage=0` | Plugin |
| `msaaCentroid` | `0` | `msaaCentroid=0` | Plugin |
| `smaa` (or `aa=smaa`) | `0` | `smaa=0` | Plugin |
| `shadowSoftness` | `0` (off) | `shadowSoftness=0` | Plugin |
| `hdr` | `0` | `hdr=0` | Plugin |
| `hdrPaperWhite` | `0` | (only used with `hdr`) | Plugin |
| `hdrHighlights` | `0` | `hdrHighlights=0` | Plugin |
| `hdrPeak` | `0` | (only used with `hdr`) | Plugin |
| `uiScale` | `100` | `uiScale=100` | Executable |

`parallelLoading` has eight sub-keys, which are described under [Loading](#loading).

The sections below say what each key changes.

## Skinning

**`gpuSkinning`** (default `1`). The original transforms the vertices of every character on the CPU, every
frame. With this key the bone matrices are sent to the graphics card and a vertex program does the work.
The plugin offers this through an extension of its interface. A primitive that does not fit the GPU path
uses the CPU path. Everything uses the CPU path when the device has no vertex shader 2.0 or fewer than 256
vertex shader constants.

**`gpuBatchSkinning`** (default `1`). The engine draws distant characters in batches. With this key those
batches use the GPU path of `gpuSkinning` as well, instead of skinning on the CPU. The key has no effect
when `gpuSkinning` is off.

## The Direct3D 9Ex device

These keys are read by the graphics plugin.

**`d3d9Ex`** (default `1`). The plugin creates an `IDirect3DDevice9Ex` instead of a plain Direct3D 9 device.
Such a device is not "lost" when the user switches away from a full screen game or the display mode
changes, so the client does not have to release and rebuild its resources, and a failed mode switch keeps
the mode that works. Direct3D 9Ex has no managed resource pool, so the plugin keeps system memory copies of
textures and static buffers itself. When Windows cannot create a 9Ex object or device, the plugin uses the
plain device and logs that. The following five keys have an effect only on the 9Ex device.

**`d3d9ExFlipModel`** (default `1`). A windowed 9Ex device presents through the flip model
(`D3DSWAPEFFECT_FLIPEX`).

**`d3d9ExKeepSwapChain`** (default `1`). Windows can report `S_PRESENT_MODE_CHANGED` although the display
mode that the swap chain was made for has not changed. With this key the plugin resets the device only when
the mode really changed. With `0` it resets the device for every such report.

**`d3d9ExNoDirectDraw`** (default `1`). The plugin asks DXGI for the amount of video memory and creates no
DirectDraw object. With `0` it creates a DirectDraw object for that question, as the original does.

**`d3d9ExRetryCreate`** (default `1`). If the client starts while the display is off, creating the 9Ex
device fails for every format. With this key the plugin makes a new Direct3D object once the display is
there and searches for a device again, a limited number of times, before it settles for the plain device.

**`maxFrameLatency`** (default `1`). The value is passed to `SetMaximumFrameLatency` of the 9Ex device. It
is the largest number of frames the client queues ahead of the screen. A lower value shortens the delay
between input and picture. `0`, a negative value or a word means "do not set it", which leaves the
driver's default. Values above 16 are treated as 16. Without a 9Ex device the key has no effect.

## Loading

**`parallelLoading`** (default `1`). Changes how a file is found and read, not which bytes a read returns.
Loose files are looked up in an index of the client directory instead of asking the file system each
time. Archive entries are found through one hash index over all mounted archives. Archives are read
through memory-mapped views. Worker threads decompress files and read ahead the files that a loading scene
names. The sub-keys are read only when `parallelLoading` is on:

| Sub-key | Default | Meaning |
|---------|---------|---------|
| `parallelLoadingLooseIndex` | `1` | Use the index of loose files. |
| `parallelLoadingArchiveIndex` | `1` | Use the hash index over the archives. |
| `parallelLoadingMappedArchives` | `1` | Read archives through memory-mapped views. |
| `parallelLoadingWorkers` | `1` | Use worker threads. |
| `parallelLoadingReadAhead` | `1` | Let the workers read ahead (needs the workers). |
| `parallelLoadingThreads` | `0` | Number of worker threads, at most 16. `0` is automatic. |
| `parallelLoadingPrefetchMegabytes` | `64` | Memory budget of the read ahead, 0 to 512. |
| `parallelLoadingViewMegabytes` | `96` | Address space budget of the mapped views, 8 to 512. |

With `parallelLoadingThreads=0` the client uses the number of processors minus three, but at least 1 and at
most 4 threads.

**`shaderCache`** (default `1`). The vertex programs of the game data are assembled or compiled when a
shader is first used. With this key the results are stored on disk and taken from there in later runs. The
directory is `%LOCALAPPDATA%\SwgClientReconstructed\ShaderCache`; the environment variable
`SWG_SHADER_CACHE_DIR` names another one. The directory can be deleted at any time, and the client fills
it again. This key is read by the graphics plugin.

**`fastLoadingScreen`** (default `1`) and **`fastLoadingScreenFrameRate`** (default `240`). While a scene
loads, the client still runs frames to draw the loading screen, and each frame does a part of the loading
work. Held to the normal frame rate limit, that makes loading slow. With `fastLoadingScreen` the loading
frames run at `fastLoadingScreenFrameRate` frames a second instead. `0` means no limit, and the largest
value is 1000. A value that is negative or not a number keeps the default. The loading limit is never lower
than the normal limit, and there is none when the normal limit is "no limit".

**`fastGroundLoad`** (default `1`). When a ground scene loads, the list of files to cache is walked on a
thread of its own, and the triangle tests that sort collision geometry into buckets run on worker threads.
The calls and their results are the same, in the same order.

## The HLSL compiler

**`hlslInProcess`** (default `1`). Part of the vertex programs of the game data are HLSL source (programs
that start with `//hlsl`). The original compiles them with the compiler inside `s207_r.dll` of the game
installation. That is a 32-bit library, which the 64-bit client cannot load, so without this key the
plugin starts the 32-bit helper program `hlslHelper.exe`, which loads `s207_r.dll` and compiles for it (see
[x64.md](x64.md)). With this key the plugin compiles the programs in its own process with a 64-bit
compiler DLL of the system, and needs neither the helper nor `s207_r.dll`. Read by the graphics plugin.

- **Which DLL.** `D3DCompiler_47.dll`, which is part of Windows. The environment variable
  `SWG_HLSL_INPROCESS_DLL` replaces it with a list of DLLs separated by `;`, and the first one that loads
  is used. A name without a directory is looked for in the system directory of Windows only; a full path
  loads that file. A DLL is used through `D3DXCompileShader` when it exports that function (the 64-bit
  `d3dx9_24.dll` to `d3dx9_43.dll` of the DirectX end-user runtime), else through `D3DCompile` (the
  `D3DCompiler_NN.dll` files).
- **The program text.** A `D3DXCompileShader` DLL gets the programs as they are. A `D3DCompile` DLL does not
  accept them as they are, so the plugin rewrites the program, its include files and its macro definitions
  in three places:
  - The name `point` is a keyword of that compiler. A macro renames it.
  - An input register on a member of the vertex structure (`: register(v0)`) is removed. Direct3D 9
    connects a vertex stream to a program through the declared usage, not through the register number.
  - The line `#pragma def(...)` is removed. The compiler then defines the constants that a program needs
    in the program itself, with the same values.

  Removed text becomes spaces, so the line and column numbers in the messages of the compiler stay those
  of the files.
- **The result.** The compiled programs are not the bytes that the original compiler produces. The shader
  cache keys its entries on the DLL that compiled them (its file, the function it is called through and the
  revision of the rewriting), so entries of this compiler and of the helper never mix. Entries that
  `hlslHelper.exe --prewarm` writes are for the helper and are not used by this compiler.
- **The fallback.** When no DLL can be loaded, the plugin uses the helper, as with `hlslInProcess=0`.
- **The log.** When the plugin meets the first HLSL program, it writes one line that starts with
  `Direct3d9 [ClientImprovements] hlslInProcess:`. It names the DLL and whether the programs are rewritten
  for it, or it says that `hlslInProcess=0` (or `SWG_HLSL_INPROCESS=0`) turned it off, or why no DLL could
  be loaded, and that the helper compiles. With `enabled=0` no such line is written. The key is not part of the
  `ClientImprovements:` line of the start-up.
- **The environment variable `SWG_HLSL_INPROCESS`.** When the configuration does not set the key,
  `SWG_HLSL_INPROCESS=0` turns the in-process compiler off. A key in the configuration wins.

## Frame rate and timing

**`frameRateLimit`** (default `auto`). The original client limits itself to 30 frames a second. With the
improvements on, the limit of an interactive run is:

| Value | Limit |
|-------|-------|
| absent, `auto` or `refresh` | The refresh rate of the primary display, at most 144. |
| `0` | No limit. |
| `30` | The original's limit. |
| another number | That many frames a second, at most 1000. |

When the refresh rate cannot be determined, `auto` means 60. A negative value, or a word that is not a
number, counts as absent.

Several rules of the game depend on the original's 30 frames a second: the clock of the user interface, the
network pump, the schedulers, key repeats, camera smoothing. Whenever the limit is not 30, the client feeds
those rules the frames of a 30 frames a second clock, so they behave as in the original while the picture
is drawn more often. With `frameRateLimit=30` nothing is emulated.

The command line option `--frame-rate-limit <n>` overrides this key (`0` for no limit, `original` for 30).
With `enabled=0` the key is not read and the limit of an interactive run is 30.

**`framePacing`** (default `1`). The frame limiter waits on a high resolution waitable timer and spins for
the last fraction of a millisecond. With `0` it uses the `Sleep` loop of the original. On a Windows
version without such a timer the client uses the original's wait and says so in the log.

**`fastMessagePump`** (default `1`). At the start of every frame the client processes the window messages.
The original looks at each message with `PeekMessage` and then takes it with `GetMessage`. With this key
one `PeekMessage` call does both. The same messages are processed in the same frame.

**`fastFpuControl`** (default `1`). The precision code (see [architecture.md](architecture.md)) reads the
x87 control word very often. With this key the reads of the main thread are answered from a copy that the
client keeps exact, and a write of the value that is already in force is skipped. In the 64-bit client the
control word is a variable of the program already (see [x64.md](x64.md)), so the key does not change how
it is read; it still skips the writes of the value in force.

## Rendering

**`fastRendering`** (default `1`). The plugin remembers the shader constants and vertex declarations it
has set, and does not call the device again with the same value. Read by the graphics plugin.

**`anisotropicFiltering`** (default `16`). The value is the maximum anisotropy for the textures of 3D world
surfaces: mipmapped 2D textures in passes that test depth. The plugin uses the smaller of this value and
what the device supports. `0` and `1` keep the original filters. The user interface, the sky and lookup
textures are never changed. Read by the graphics plugin.

**`cachedShadowVolumes`** (default `1`). A shadow volume is the extruded outline of an object as seen from
the light. With this key the extruded volume is kept between frames and is rebuilt only when the light
direction changes which faces point to the light.

**`fastAppearances`** (default `1`). When a character is drawn, calls that would hand the plugin a light
list or a fade value that it already holds are skipped. In addition, a detail level that is no longer used
is kept for the same length of real time as it would be at 30 frames a second, not for the same number of
frames.

**`boundedCaches`** (default `1`). The graphics plugin has one dynamic index buffer. Its size comes from the
key `[Direct3d9] dynamicIndexBufferSize`, in units of 512 indices. The plugin's own default is 64. With
this improvement the default is 1024. A buffer that is too small is discarded and allocated again several
times a frame in crowded scenes, and with some display drivers that makes the memory use of the process
grow over a long session. A value that the configuration sets for `dynamicIndexBufferSize` is always used
as it is.

**`dpiAware`** (default `1`). The process declares itself per-monitor DPI aware before it creates its
window. On a display with a scale other than 100 % Windows then does not stretch the window: one pixel of
the back buffer is one pixel of the screen. With `0` the process stays as Windows starts it, DPI unaware
like the original, so Windows stretches its window on a scaled display. DXVK would make the process DPI
aware by itself (its option `d3d9.dpiAware`), so with `0` and the Vulkan renderer the plugin adds
`d3d9.dpiAware = False` to the environment variable `DXVK_CONFIG` before it loads DXVK, and says so in the
log; a `DXVK_CONFIG` that sets `d3d9.dpiAware` already is left as it is. The plugin reads the key too, to
lay out the frame of a windowed client for the DPI of its monitor.

**`renderer`** (no default value). Chooses the library that implements Direct3D 9: the one of Windows
(`d3d9`), or DXVK on Vulkan (`vulkan`). This key is a word, not a switch. When it is absent, the client
tries Vulkan and falls back to Direct3D 9. See [renderer.md](renderer.md).

## Game objects and collision

**`fastAlters`** (default `1`). Every frame the engine updates ("alters") the objects that asked for it.
With this key the bookkeeping of that loop is cheaper: the objects of the next frame wait in a list
instead of a map, and slot lookups and flags are cached. The same objects are updated, in the same order,
with the same results.

**`fastObjectWork`** (default `1`). Inside the update of an object some results are reused when their
inputs did not change, for example the ground height under a creature that stands on the same terrain
geometry as in the frame before.

**`fastCollision`** (default `1`). A mesh collision test runs the original triangle test only for the
triangles that a conservative bounding volume tree cannot rule out. The results are the same.

**`fastCharacterSheet`** (default `1`). The original hides the character sheet the first time it opens in
a session and shows it only after a fixed 2-second wait, so the first opening seemed to lag while later ones
were immediate. With this key the first opening is shown as soon as the server's answer has filled the
sheet (one round trip; measured 197 ms instead of 1997 ms). If no answer comes, the 2 seconds still show
it. Later openings are unchanged. With `0` the original's wait is kept.

**`safeTeardown`** (default `1`). The terrain builds its chunks on a worker thread. With this key that
thread is stopped before the terrain object it works for is destroyed. With `0` the order of the original
is kept.

**`smoothPlay`** (default `1`). A group of measures against single long frames during play:

- In a frame of play, the callbacks of finished background loads stop after 8 milliseconds and continue in
  the next frame. Loading screens are not affected.
- The user interface looks up its string keys through a per-thread cache, and it remembers conversions of
  property strings and sorted name lists that it would otherwise redo when a window opens for the first
  time.
- The texture of the planet map is read ahead (this part needs the worker threads of `parallelLoading`).
- The optional run time statistics are collected on a thread of their own.

## Visual upgrades

These keys improve the picture: resolution scaling, multisampling, SMAA edge smoothing, soft shadow edges
and HDR output. Unlike the other improvements they cost GPU time, so **every one of them is off by default**.
They are built into the graphics plugin with the Direct3D 9 API alone, so they work with both renderers
(DXVK and the Direct3D 9 of Windows, see [renderer.md](renderer.md)); HDR needs DXVK. With every key absent
or at its default, the plugin makes the same Direct3D 9 calls as without this code.

The plugin reads the keys once, when it creates the device, so a change takes effect at the next start of
the client. The start-up line `ClientImprovements: ...` does not list them. Each key that is set writes a
line `Direct3d9 [ClientImprovements] <key>: <text>` to the log, also when a value is corrected or an upgrade
is refused; at the defaults nothing is logged. With `enabled=0` none of them is read. The setup program has
a page for them (see [configuration.md](configuration.md#the-setup-program)).

**How they work.** `renderScale`, `msaa`, `smaa` and `shadowSoftness` draw the 3D scene into a target of the
plugin's own. The game marks where the 3D scene ends and the user interface begins; there the scene is
resolved, filtered and copied into the window's back buffer, and the user interface is drawn on top at the
window's resolution. The user interface therefore stays sharp at every setting. Without a user interface
(a loading screen, an offline replay) the scene is finished at the end of the frame.

**`renderScale`** (default `100`, off) and **`renderScaleFilter`** (default `bicubic`). The 3D scene is drawn
at `renderScale` percent of the window's width and height, 50 to 200, and filtered to the window's size.
Above 100 it draws more pixels than the screen has (supersampling: smoother edges, steadier fine detail);
below 100 it draws fewer (faster, blurrier). A value below 50 becomes 50, above 200 becomes 200, and 0, a
negative value or a word means 100. `renderScaleFilter` is `bicubic` or `bilinear`; another word means
`bicubic`. A scene larger than the device's largest render target, or one whose surfaces would need more
than half of the free video memory, is made smaller, and the log says so.

**`msaa`** (default `1`, off). The 3D scene is drawn with `2`, `4` or `8` samples a pixel and resolved before
the user interface. It smooths the edges of polygons; textures and the user interface do not change. Another
number becomes the next lower of these, and a device that does not offer a count takes the next lower one it
offers. The Direct3D 9 of NVIDIA resolves the samples gamma-corrected and DXVK averages them, so smoothed
edges are slightly brighter on the Direct3D 9 of Windows.

**`msaaAlphaToCoverage`** (default `0`) and **`msaaCentroid`** (default `0`) are read only with `msaa` above 1.
`msaaAlphaToCoverage` lets alpha-tested draws without blending take their coverage from their alpha, where the
device offers a way to do that. Every alpha-tested pass of the game's current content also blends, so it
changes no draw there. Centroid sampling is not available in this plugin: `msaaCentroid` only writes a log
line that says so.

**`smaa`** (default `0`; `aa=smaa` means the same). SMAA 1x edge smoothing (Jimenez et al., 2012) on the 3D
scene before the user interface. It also smooths alpha-tested foliage, which `msaa` does not reach. With
`msaa` 2 or higher SMAA does not run, and the log says so. The first frame after the device is created
checks SMAA's result once, which delays that frame (by about 25 ms on the Direct3D 9 of Windows, 3 ms on
DXVK); a device on which the check fails draws without SMAA.

**`shadowSoftness`** (default `0`, off). The game's stencil shadows have a hard edge. With a value from 1 to
4 the edge is blurred over about that many pixels of the window, with weights from the scene's depth so that
the blur does not spread onto objects in front. The shape and the darkness of the shadows do not change. The
game's own shadow option must be on; this key does not turn shadows on. With `msaa` above 1 the depth of the
scene can be read only on adapters that offer the RESZ depth resolve; on the others the soft edges are
refused with a log line and the shadows are drawn as without the key. A device without stencil bits, without
shader model 3.0 or without the INTZ depth format refuses them as well.

**`hdr`** (default `0`), **`hdrPaperWhite`**, **`hdrHighlights`**, **`hdrPeak`**. Experimental. On a monitor
that has Windows HDR turned on, the client presents an scRGB swap chain (`A16B16G16R16F`) instead of an
8-bit one. It needs DXVK (`renderer=vulkan`) and a window: on the Direct3D 9 of Windows the key does nothing,
and in full screen the picture is SDR until the client is back in a window. The game still draws its usual
8-bit frame, and a short pass before each present converts it, with white at the paper white; screen shots
remain SDR pictures. When Windows HDR is turned on or off, or the window moves to another monitor, the
client chooses again. The other three keys are read only with `hdr` on:

- `hdrPaperWhite`: the brightness of white in nits, 80 to 400. `0` (the default) takes the SDR white level
  that Windows sets for the monitor.
- `hdrHighlights`: `1` keeps what the 3D scene draws brighter than white (glows, glints, the hyperspace
  streaks) and rolls it off towards `hdrPeak`. The user interface stays at white or below. With the game's
  bloom on, the bloom's 8-bit copy of the scene removes most of the highlights.
- `hdrPeak`: the brightest value of the highlights in nits, 80 to 10000. `0` (the default) takes the peak
  luminance that Windows reports for the monitor.

On NVIDIA, the driver treats a window of a Vulkan program whose engine name is exactly "DXVK" as an SDR
surface, so the HDR picture would look darker, more saturated and clipped at the SDR white level. With `hdr`
on, the client therefore changes DXVK's engine name to "DXVk" in memory right after loading DXVK (the file
is not changed, and with `hdr=0` nothing is), and logs a line saying so. Checked on one physical HDR monitor
(an NVIDIA RTX 3080 Ti with a QD-OLED monitor): with `hdrHighlights=0` the HDR picture then matches the SDR
picture Windows shows. `hdrHighlights=1`, AMD and Intel have not been checked on a physical HDR monitor yet.
With HDR the client presents without vsync: with vsync, DXVK waits for every frame to be shown, and a window left
in the background for a long time stopped showing frames on that path, so the client froze after a long
alt-tab. Windows still composes the window, so it does not tear, and the frame rate limit paces it.

**Combinations.** `renderScale` and `msaa` work together: the scene is drawn scaled with samples, resolved,
then filtered. `smaa` with `renderScale` runs on the scaled scene before the filter. `shadowSoftness` works
with `renderScale` and `smaa`; its blur follows the scale.

**Cost.** Measured at 2560 x 1440 on an RTX 3080 Ti, with an offline replay of Theed; GPU time added per
frame, Direct3D 9 of Windows / DXVK:

| Setting | GPU time added (ms) |
|---------|---------------------|
| `renderScale=150` | 0.51 / 0.92 |
| `renderScale=200` | 1.24 / 2.19 |
| `msaa=4` | 0.70 / 1.71 |
| `smaa=1` | 0.12 / 0.17 |
| `shadowSoftness=2` | 0.07 / 0.12 |
| `hdr=1` | - / 0.05 |

## Interface scale

**`uiScale`** (default `100`). The size of the 2D interface in percent, 50 to 200. At 100 one interface
pixel is one window pixel, as in the original. At 150 the windows, text and HUD are drawn one and a half
times as large; at 75 they are smaller and more of them fit on the screen. It helps most on a high
resolution monitor, where the original interface is small (with `dpiAware` on, the window has the
monitor's physical pixels).

The interface is laid out on a screen of the window's size divided by the scale, and drawn scaled back up
to the window. Mouse input, the names and chat bubbles over characters, target boxes, clicking on objects in
the world, the 3D views in windows and the radar are converted to match. Text and images are enlarged by
the graphics card, so at sizes other than 100 they are a little softer than at 100.

Above 100 the scale is lowered where needed so that the interface's screen stays at least 800 x 600, the
smallest screen the original windows are laid out for: 200 on a 1920 x 1080 window gives 180. A value of 0,
a negative value or a word means 100; values outside 50 to 200 are clamped. The scale is read at start-up.
Changing it resets the saved window positions, as a change of resolution does. The setup program offers it
on its Visual quality page. The log line `UiScale ([ClientImprovements] uiScale): ...` gives the scale in
use and the size of the interface's screen.

Not converted yet: in space, the waypoint and lead-target markers and the trail of the virtual joystick are
still placed as at 100. The mouse cursor keeps its size.

## Notes for developers

- **Two readers.** Code in the executable reads the keys through `src/shared/clientImprovements`
  (`ClientImprovements::isOn`). The graphics plugin is a separate module and reads its keys itself, through
  the configuration functions that the executable exports, with the same defaults (`improvementOn` in
  `Direct3d9Support.cpp`). If you add a key, add it to `ClientImprovements::describe` as well, so that the
  start-up line stays complete.
- **Log lines.** The executable reports what an improvement did in lines that start with
  `ClientImprovements:`. The plugin's lines contain `Direct3d9 [ClientImprovements] <key>:`.
- **Test switches.** Two environment variables set keys for one run without editing a file. They exist for
  automated test runs: `SWG_CLIENT_IMPROVEMENTS=0` (or `1`) sets `enabled`, and
  `SWG_CLIENT_FRAME_RATE_LIMIT=<n|auto>` sets `frameRateLimit`. A `-s ClientImprovements ...` option on the
  command line is applied later and therefore wins.
- **Automated runs.** The automated command line modes (`--smoke` and the offline scenes) have no frame
  rate limit unless `frameRateLimit` is set in the configuration or `--frame-rate-limit` is given.
- **"v1.0" in comments.** Comments in the code call the code path without an improvement "the v1.0 path"
  or "as v1.0". It is the behaviour of the branch `original`, which is the state of the code before any
  improvement was added.
- **The visual upgrades' shaders.** Their programs are HLSL files beside the plugin's sources
  (`Direct3d9*.hlsl`), compiled with the `fxc` of the Windows SDK into checked-in headers
  (`Direct3d9*Shaders.h`). After a change to an `.hlsl` file, run the matching `scripts\build\Regen-*Shaders.ps1`;
  with `-Check` the script only compares the header with what `fxc` makes.
- **A new improvement** should follow the same rules: a key in this section with the default on, the code
  path without it intact behind the key, one log line that says what happened, and an entry in this
  document.
