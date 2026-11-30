# Contributing

This document is for a developer who wants to change the code: the conventions the code uses, how to add
code and a test, what must never be committed, and how to report a problem. Read
[architecture.md](architecture.md) first for the structure of the client, and [building.md](building.md)
for how to build and run it.

## Contents

- [What a change has to keep](#what-a-change-has-to-keep)
- [Names](#names)
- [Formatting](#formatting)
- [Comments](#comments)
- [Adding code](#adding-code)
- [Adding a test](#adding-a-test)
- [What must never be committed](#what-must-never-be-committed)
- [Reporting a problem](#reporting-a-problem)

## What a change has to keep

The client is a reconstruction of the Star Wars Galaxies Pre-CU client of April 2005. Its reference is the
behaviour of that client. A few rules follow from this:

- **Behaviour of the original stays.** Code that looks unusual is often the way the original does it,
  and a comment usually says so. Do not replace it with something tidier unless you know that the
  behaviour stays the same.
- **Arithmetic stays.** Some arithmetic keeps the evaluation order and the x87 rounding of the original.
  Do not reorder or "simplify" it. The rules are in the section "The precision code" of
  [architecture.md](architecture.md).
- **Something new gets a switch.** A change that the original does not have (a speed-up, a new display
  feature) goes behind a key in the section `[ClientImprovements]`, with the code path without it left
  intact. See [improvements.md](improvements.md).
- **Nothing pretends.** A code path that is missing logs `UNIMPLEMENTED` and does nothing. It never
  reports success for work that it did not do.
- **x64.** The code on this branch builds for x64. The 32-bit client is on the branch `original`. See
  [x64.md](x64.md) for the places where the 64-bit client differs from the original.

## Names

Most of the code uses one style:

- Types are `PascalCase`. Functions and variables are `camelCase`: `Plane::findIntersection`,
  `Object::getPosition_w`.
- A file is named after the class it holds: `Plane.h`, `Plane.cpp`.
- Members are `m_name`: `m_normal`, `m_objectToParent`.
- Static members of a class are `ms_name`. Variables that are local to a file are `s_name`, and they are
  by far the more common of the two. A few globals are `g_name`, and thread-local variables are `t_name`.
- Constants are mixed, and the prefix carries no reliable meaning: `cs_name`, `cms_name`, `kName` and
  upper case all occur. When you add one, follow the file you are in.
- A suffix names the coordinate space of a value: `_w` world, `_p` parent, `_o` object, `_l` local. `_a2b`
  is a transform from space a to space b: `getTransform_o2w()` is object to world, and
  `Plane::transform_p2l` takes a plane from parent space to local space.
- IFF loading: the tags of chunks and forms are `TAG_XXXX` constants (`TAG_FORM`, `TAG_0000`). A class has
  one `load_NNNN(Iff &)` function for each version of its file format (`load_0000`, `load_0001`), and the
  version tag of the file picks one.
- A library is installed by a class or namespace `Setup<Library>` with `install` (and often `remove`)
  functions, and it reads its configuration keys in a class `Config<Library>`: `SetupSharedMath`,
  `ConfigClientGraphics`.
- CMake targets are lower case with underscores and a prefix for the layer: `swg_shared_math`,
  `swg_client_audio`.

Two libraries use another style, and keep it:

- The widget library `src/client/ui` (with `uiData` and `uiMenu`): functions in `PascalCase`
  (`GetProperty`, `ProcessMessage`) and members with an `m` prefix (`mStyle`, `mText`).
- `src/shared/network/UdpLibrary`: functions in `PascalCase` (`UdpManager::GiveTime`), members as `m_name`.

When you work in one of these, use its style.

## Formatting

There is no formatter configuration in the repository. Follow the file you are in:

- Four spaces for indentation, no tabs.
- An opening brace goes on a line of its own.
- Lines are long. Many files use lines of 150 columns and more, and comments run to the same width. Do not
  re-wrap code that you are not changing.
- Headers use include guards of the form `SWG_<LIBRARY>_<FILE>_H`.
- The code is compiled with `/W4`. Keep new code free of warnings.
- Source files are ASCII or UTF-8 (the build passes `/utf-8`).

## Comments

- **File header.** A file starts with one line that says what it is, followed by notes when they are
  needed:

      // Plane.h -- plane {normal, d} with signed distance n.p + d.

  A `.cpp` file can refer to its header: `// Plane.cpp -- see Plane.h.`
- **Say what and why.** A comment explains what the code does and why it does it that way. "The original
  does X here" is a good comment when that is the reason for unusual code. Write complete sentences.
- **Layout facts.** Where a class keeps a layout, its members carry their offset (`// +0x1c`), virtual
  functions their slot (`// slot 4`), and the class ends with a layout assert:

      SWG_PORTABLE_LAYOUT(sizeof(Plane) == 16, "Plane is {Vector normal; float d}");

  `SWG_ORIGINAL_LAYOUT` and `SWG_PORTABLE_LAYOUT` are explained in [architecture.md](architecture.md).
  When you add a member to such a class, keep the comments and the assert true.
- **Code without a counterpart in the original** says so where it starts, for example
  `// new code, no counterpart in the original` or `// improvement`. This tells a reader that the code may
  be changed without regard to the behaviour of the original.
- **Interface entries.** An entry of a `Host`, `Externals` or `Services` table carries a comment that names
  the function it stands for (see [architecture.md](architecture.md)).
- **Missing code.** A path that is not implemented logs `UNIMPLEMENTED: <what>`, and the text names the
  function or the feature. Use the helper for this that the library already has.
- **Keep private things out.** A comment or a log string must not contain a personal name, an account
  name, a host name, or a path of your own machine.

## Adding code

1. **Find the library.** The top-level `CMakeLists.txt` lists every library with the classes it holds.
   Code belongs in the library whose classes it works with.
2. **Add the files to the target.** List a new `.cpp` file in the `add_library` call of the
   `CMakeLists.txt` of the library. No source file is picked up automatically.
3. **A new library** gets a directory of its own with a `CMakeLists.txt` that defines one static library
   target, publishes its directory with `target_include_directories(... PUBLIC ...)` and uses `/W4`. Add
   an `add_subdirectory` line to the top-level `CMakeLists.txt` at the place its dependencies allow, with
   a comment that names its classes.
4. **Calls into another library** that the library cannot link go through a `Host`, `Externals` or
   `Services` interface: an entry with a default and a comment, and a binding in the place that binds the
   neighbours of the library. See [architecture.md](architecture.md).
5. **Start-up and cleanup.** A subsystem is installed by an `install` function that the start-up calls,
   and it registers its `remove` function with `ExitChain::add`.
6. **Configuration.** Read a key with a default, so that an absent key is never an error, and describe a
   new key in [configuration.md](configuration.md). A key of an improvement goes into the section
   `[ClientImprovements]` and is described in [improvements.md](improvements.md).
7. **Floating point.** In functions that use `X87::Rounder`, `X87::Ext` or `X87::Instr`, keep the order of
   the operations and the rounding calls. Do not change the instruction sequence of a routine in an
   `_x64.asm` file.
8. **x64 only.** Code on this branch is written for x64; do not add branches for `_M_IX86`. The exceptions
   are the few files that the 32-bit `hlslHelper.exe` also compiles: `DllExport.cpp`, `DllExportNames.h`,
   `FloatingPointUnit.cpp`, `LayoutAssert.h`, `X87Precision.h` and `HlslCompilerHost.h`. There the branches
   for `_M_IX86` and `_M_X64` stay, and a change keeps both. Do not assume that a pointer has 4 bytes.
9. **Log what matters.** `Log::write` writes to the client log. A new feature that can fall back, or that
   can be turned off, writes one line that says which path it took.

Build the change and run the tests before you send it:

    scripts\build\Build.ps1 -Config Release -Arch x64 -WithTests
    scripts\build\Test.ps1 -Config Release -Arch x64

[building.md](building.md) describes the scripts and their options.

## Adding a test

Tests are in `tests/`, one directory per group, and they are registered with CTest. A test is a plain
program: its `main` returns 0 when it passes and another value when it fails. There is no test framework.
Many tests use the small macros of `tests/foundation/TestHarness.h`:

    #include "Plane.h"
    #include "TestHarness.h"

    #include <cstdio>

    int main()
    {
        const Plane plane(Vector::unitZ, 0.0f);
        CHECK(plane.getD() == 0.0f);
        CHECK_EQ(plane.getNormal().z, 1.0f);
        std::printf("plane_test: %d checks, %d failures\n", TestHarness::checks(), TestHarness::failures());
        return TestHarness::failures() ? 1 : 0;
    }

To add one:

1. Put the source file into the directory of its subject under `tests/`, or make a new directory.
2. In the `CMakeLists.txt` of that directory, define the program, link the library under test, and
   register the test with a time limit:

       add_executable(plane_test plane_test.cpp)
       target_link_libraries(plane_test PRIVATE swg_shared_math)
       target_include_directories(plane_test PRIVATE ${CMAKE_SOURCE_DIR}/tests/foundation)
       add_test(NAME plane_test COMMAND plane_test)
       set_tests_properties(plane_test PROPERTIES TIMEOUT 120)

3. A new directory needs an `add_subdirectory` line in `tests/CMakeLists.txt`.

Things to know:

- **Link little.** A unit test links only the library under test. The functions of other libraries that
  the library calls go through `Host`, `Externals` or `Services` interfaces. The test leaves their
  defaults in place or assigns its own functions, and restores the defaults at the end (see
  [architecture.md](architecture.md)).
- **Floating point precision.** A test program runs at the 53 bit precision a Windows thread starts with,
  unless it installs `FloatingPointUnit`. The library code reads the setting and works at both.
- **Tests that need game data.** Some tests read files of a game installation. CMake finds the
  installation through the variable `SWG_CLIENT_DIR`, which can be set as an environment variable or with
  `-DSWG_CLIENT_DIR=<dir>` (`cmake/SwgInstall.cmake`). Such a test must skip, not fail, when there is no
  installation: it returns 77, and its registration sets `SKIP_RETURN_CODE 77`. Never copy game data into
  the repository to make a test independent of the installation.
- **Labels.** A test that takes long gets the label `slow`. `scripts\build\Test.ps1 -Fast` runs every test
  without that label.
- **No dialogs.** Test programs are linked with `tests/common/NoErrorDialogs.cpp`, so a failed assertion
  of the C runtime goes to `stderr` and fails the test instead of opening a message box.

## What must never be committed

This repository contains source code only. The game itself is not part of it and must stay out of it.

- **Game content.** No archive (`.tre`) and nothing that was taken out of one: no object templates,
  meshes, textures, shaders, sounds, music, string tables, data tables or `.ui` files, in the original
  form or converted.
- **Files of a game installation.** No executable and no library of an installation (for example
  `dpvs.dll`, `Mss32.dll`, `s207_r.dll`), no icons or images taken from them, and no configuration file of
  an installation. The build reads such files from the installation of the user where it needs them. The
  icon of the setup program is an example: the build extracts it from the installation into the build
  tree when an installation is there, and builds without the icon otherwise.
- **Test data that is game data.** A test that needs game files reads them from `SWG_CLIENT_DIR` and skips
  without it. Recorded network traffic of a game session does not belong in the repository either.
- **Personal data.** No account names, passwords, server addresses of your own, client logs, crash dumps
  or screenshots that show them.
- **Third-party binaries.** No driver files, no redistributable packages, no other binaries. The one
  exception is DXVK's `d3d9.dll` in `third_party/dxvk`, an unmodified release file whose README names the
  version and the checksums; update it only as that README says. Vendored source code with a licence that
  allows it is also allowed. It lives in `third_party/` or `src/third_party/`, and it carries its licence
  text and a note of where it comes from.
- **Build output.** Nothing from `build/` or `out/`.

The `.gitignore` file already excludes `*.tre`, `*.exe`, `*.dll` and the build directories. Do not force
such a file in. If game content was committed by mistake, say so at once instead of just deleting it in a
later commit, because it remains in the history.

## Reporting a problem

Report a problem in the issue tracker of the repository. A report that can be acted on contains:

- **What you did, what you expected, and what happened.** Give the steps from the start of the client.
- **The build.** The commit and the configuration (Debug or Release).
- **The machine.** The Windows version, the graphics card and its driver version, and whether the client
  ran on Direct3D 9 or on Vulkan. The line of the log that contains `in use:` names the renderer (see
  [renderer.md](renderer.md)).
- **The log.** `SwgClient_recon.log` is written next to `SwgClient_r.exe`. The log of the run before is
  kept as `SwgClient_recon.log.previous`. If you have started the client again since the problem, the
  `.previous` file is the one that shows it.
- **The crash report**, if the client crashed: the text report that was written next to the log. A
  minidump (`.mdmp`) is written beside it; offer it, but do not post it publicly, because it contains
  memory of the process.
- **Whether it happens with the improvements off.** Start the client once with
  `-s ClientImprovements enabled=0` (see [improvements.md](improvements.md)) and say whether the problem
  remains. This tells whether an improvement causes it.

Before you post a log, read it and remove what you do not want to publish, such as an account name or a
server address. Do not attach game files.

For something that should not be discussed in public, write to admin@swg.ninja.
