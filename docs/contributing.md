# Contributing

This document describes the conventions of the code as it is written today, how to add code and a test,
what must never be committed, and how to report a problem. Read [architecture.md](architecture.md) first;
this document assumes you know how the libraries are laid out and how they call each other.
[building.md](building.md) explains how to build and how to point the build at a game installation.

## What a change should respect

- **The original client is the reference for behaviour.** This is a reconstruction of the Star Wars Galaxies
  Pre-CU client of April 2005. When the original does something in a particular way, this code aims to do
  it the same way, including behaviour that looks odd. A change that makes the client behave differently on
  purpose (a fix of an original bug, a new feature) must say so in the code, next to the change.
- **The repository contains code only.** It contains no game content, and it must stay that way. See
  [What must never be committed](#what-must-never-be-committed).
- **Numeric code is exact on purpose.** Do not simplify arithmetic that keeps an evaluation order or uses
  the `X87` helpers. See "Numeric precision" in [architecture.md](architecture.md#numeric-precision).
- **Libraries stay separate.** A library does not include or link a library that is built after it. Use the
  Host, Externals and Services interfaces instead of a direct call.

The code is published under the licence in [../LICENSE](../LICENSE). Contribute only code that you may
publish under it.

## Naming

The code follows the naming of the original engine. Keep to what the surrounding file does.

| Thing | Convention | Examples |
|-------|------------|----------|
| Class, struct | `PascalCase`; the file pair is named after its main class | `TreeFile`, `CuiMediator` |
| Function, method | `camelCase` | `getKeyInt`, `runGameLoopOnce`, `addSearchTree` |
| Non-static member | `m_` + `camelCase` | `m_path`, `m_mediator` |
| Static member | `ms_` + `camelCase` | `ms_api`, `ms_rasterMajor` |
| File-scope variable | `s_` + `camelCase`, in an anonymous namespace | `s_installed`, `s_hooks` |
| Constant | `k` + `PascalCase`, or `cs_` + `camelCase` | `kFrameRateLimit`, `cs_clientGraphics` |
| Enumerator | capital prefix taken from the enum, `_`, `camelCase` | `T_bool`, `E_precision`, `GFM_wire` |
| Include guard | `SWG_<AREA>_<FILE>_H` | `SWG_FOUNDATION_EXITCHAIN_H` |
| CMake target | `swg_shared_<name>`, `swg_client_<name>` | `swg_shared_math`, `swg_client_audio` |
| Test source | `<area>_<kind>_test.cpp` | `examine_unit_test.cpp`, `math_unit_test.cpp` |

Further conventions:

- Class prefixes say which layer a class belongs to: `UI` for the widget library, `Cui` for the client UI
  layer and its managers, `SwgCui` for the screens, `Setup` for the install entry point of a library,
  `Config` for the class that reads the configuration keys of a library.
- The widget library (`src/client/ui`, `uiData`, `uiMenu`) is the exception to the method naming: its
  methods are `PascalCase` (`SetProperty`, `AddToken`). Follow it inside those directories.
- A subsystem that exists once is a class with static functions or a namespace, with `install()`,
  `remove()` and usually `isInstalled()`. `install` registers `remove` with the `ExitChain`.
- Interfaces between libraries are named `<Name>Externals`, `<Name>Host` or `<Name>Services`. Files that
  install the production side are named `<Name>Bindings.cpp`. Comments call these interfaces "seams".
- Headers are included by file name alone (`#include "Object.h"`), so a new header needs a name that no
  other library uses.
- A few files, for example `ConfigFile` and the `TreeFile` of `src/shared/file`, mark members with a
  trailing underscore instead of `m_`. Do not mix the two styles within a file.
- Some existing tests and their directories are named with a short id instead of an area (`w17_01_...`).
  The id is only a name. Name new tests after their area.
- The code is C++17. Use `nullptr`, fixed-width integer types from `<cstdint>` and the standard containers.
  Do not add a dependency on a library that is not already in the tree without discussing it first.

## Formatting

There is no formatter configuration in the repository. Match the file you edit:

- four spaces, no tabs;
- an opening brace on its own line for namespaces, classes, functions and control statements;
- `if (`, `for (`, `while (` with one space before the parenthesis;
- long lines are normal: code lines of 150 columns and more are common, and a trailing comment on the same
  line as the statement it explains is the usual place for a short remark.

## Comments

Comments carry a large part of the knowledge in this code base. The conventions are:

- **A file starts with one line that says what it is**, in the form `// Name.h -- what the file contains.`
  A longer header comment follows when the file needs it: the classes in the file, what is and is not
  covered, and the order in which things must be called.
- **Say what the code does and why.** When the reason for unusual code is that the original does it that
  way, say exactly that: "the original clears the flag before the call, so a callback sees it cleared".
  A reader must be able to tell deliberate oddness from a mistake.
- **Layout facts stay.** Comments such as `// +0x10`, `// vtable slot 8` or `sizeof 0x48` record the layout
  of a structure that is shared with other code or with data. Keep them correct when you move a member, and
  keep the `static_assert` that checks the layout.
- **Mark what is not the original's.** Code that the original does not have is marked where it is written:
  "not in the original", "test support", "TEST ONLY" or "no original counterpart", with a reason.
- **Mark what is missing.** A function that is not implemented reports it at run time, once, with a line
  that starts with `UNIMPLEMENTED`. Each interface has a small function for this (for example
  `ObjectExternals::unimplemented(what)`). Do not leave an empty function without the report: a silent gap
  is much harder to find than a logged one.
- Comments are plain `//` comments in complete sentences or clear fragments. There are no documentation
  generator tags.

What does not belong in a comment or a log string: the name of a person, a machine path, a host name, an
account name, a password, or a reference to a document or tool that is not in this repository.

## Adding code

### To an existing library

1. Put the class in the directory of the library it belongs to, as `Name.h` and `Name.cpp`, and add the
   `.cpp` to the `add_library` call of that library. The call is normally in the `CMakeLists.txt` of the
   directory; a few libraries are defined in the `CMakeLists.txt` of the parent directory (for example
   `swg_shared_file` and `swg_shared_config` in `src/shared/CMakeLists.txt`).
2. If the class has global state, give it `install` and `remove` and call `install` from the `Setup`
   function of the library, at the place where the order requires it.
3. Read configuration keys in the `Config` class of the library, with the default next to the read.
4. If the class needs something from a library that is built later, add a function to the Externals, Host
   or Services interface of your library: the declaration, a default that returns a neutral value and
   reports `UNIMPLEMENTED` once, and the production binding. Where the bindings live is listed in
   [architecture.md](architecture.md#host-externals-and-services-interfaces).
5. Add or extend a test (next section).

### A new library

1. Create the directory under `src/shared` or `src/client` with a `CMakeLists.txt` that defines a static
   library, publishes its directory with `target_include_directories(... PUBLIC ...)`, links the libraries
   it uses with `target_link_libraries(... PUBLIC ...)`, and calls `swg_target_warnings(<target>)` (warning
   level 4).
2. Add one `add_subdirectory` line to the top-level `CMakeLists.txt` (or to `src/client/CMakeLists.txt`),
   after every library it depends on, with a comment that names its classes and its dependencies.
3. Link the library into the targets that use it. The executable is defined in
   `src/game/client/application/SwgClient/CMakeLists.txt`.
4. Call its `Setup` function from the start-up sequence in `ClientMain.cpp` or from the `Setup` function of
   the library that owns it.

### Reporting from code

- `Fatal(format, ...)` is for a state the program cannot continue from. `Warning(format, ...)` is for a
  problem in data or input that the program survives. Both are declared in `Fatal.h`.
- `Log::write(format, ...)` writes a line to the client log. The application layer uses it. Text that a
  library writes to `stderr` also ends up in the client log, because the client redirects that stream.
- Never write a credential to the log. `ClientMain.cpp` redacts command line overrides whose key contains
  `password` or `loginClientID`; keep that property when you add logging near the login.

## Adding a test

Tests live under `tests/`, and every test is registered with CTest. A test is an ordinary executable: it
returns 0 on success and another value on failure.

1. Pick the directory of the area, or create `tests/<area>/` with a `CMakeLists.txt` and add
   `add_subdirectory(<area>)` to `tests/CMakeLists.txt`. Put the line above the call
   `swg_attach_no_error_dialogs(...)` in that file. That call adds an object to every test target of the
   directories listed before it, which turns C runtime assertion boxes and message boxes into an error
   message and a failing exit code, so a failing test never waits for a click.
2. Write the test as `<area>_<kind>_test.cpp` with a `main` function. `tests/foundation/TestHarness.h`
   provides `CHECK(condition)`, `CHECK_EQ(a, b)` and `CHECK_STR(a, b)` and counts failures; end `main` with
   `return TestHarness::failures() ? 1 : 0;`. Include `<cstring>` yourself when you use `CHECK_STR`.
3. Register it:

   ```cmake
   add_executable(example_unit_test example_unit_test.cpp)
   target_link_libraries(example_unit_test PRIVATE swg_shared_example)
   target_include_directories(example_unit_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../foundation)
   add_test(NAME example_unit_test COMMAND example_unit_test)
   set_tests_properties(example_unit_test PROPERTIES TIMEOUT 120)
   ```

   The names `example_unit_test` and `swg_shared_example` are placeholders. Give every test a `TIMEOUT`.
4. Replace the collaborators of the library through its interfaces: assign test functions to the hook
   table and call `resetHooks()` at the end, or install a test `Host` and restore the default with
   `setHost(nullptr)`. Code that draws can run on the recording graphics table of
   `tests/common/StubGraphicsApi.h`.

The tests in the tree need nothing but the build: they construct their own input, and the expected values
are written in the test. Most are named `<area>_unit_test`; other suffixes exist (`_bindings_test`,
`_wiring_test` and more) and say what the test covers, not what it needs. Write new tests the same way, so
that they run everywhere.

A few tests run additional groups of checks on files of a game installation when the environment variable
`SWG_CLIENT_DIR` names one, and leave those groups out otherwise. The repository never stores such files.
The comment at the top of the `CMakeLists.txt` of a test directory says what each of its tests does and
what it needs.

A test must not disturb the machine it runs on: no modal dialogs, no change of the display mode, no writes
into the game installation.

Run the tests with `scripts\build\Test.ps1` or with `ctest` in the build directory, for example
`ctest --test-dir build\x86-release -R "^examine_" --output-on-failure`. `Test.ps1 -Include <regex>` runs
only the tests whose name matches, and `-Exclude <regex>` leaves out tests by name. Before you send a
change, run at least the tests of the libraries you touched, in a Release build. State in the description
of the change which tests you ran and which checks were left out on your machine; a check that did not run
proves nothing.

## What must never be committed

The repository must remain something that can be published in full. Do not commit, in any form:

- **Game content.** No archives (`*.tre`), no files extracted from them (`*.iff`, meshes, textures,
  shaders, sounds, music, string tables, data tables, terrain, user interface pages), and no excerpts of
  them pasted into source or test files beyond the few bytes or names a test needs to identify a file.
- **Files of a game installation.** No executables or DLLs (the original client, `s207_r.dll`, `dpvs.dll`,
  `Mss32.dll`), no configuration files copied from an installation, no `profiles/` directory, no saved
  option files.
- **Code that is not yours to publish.** No source code of the original game or of any other proprietary
  product, and no machine translation of such code. Describe behaviour in your own code and words.
- **Recorded network traffic** of a real server session, and screenshots or logs that show other players.
- **Credentials and personal data.** No account names, passwords, session tokens, server addresses of
  private servers, e-mail addresses, real names, or paths that contain a user name.
- **Build output.** No `build/` directory, binaries, `.pdb`, `.obj` or log files. The `.gitignore` covers the
  common cases, but it is not a substitute for looking at what you stage.

Tests that need content read it from the user's own installation at run time and skip without it. If a test
seems to need a content file in the repository, store a digest or a description of what is expected instead.

If you find something in the repository that falls under this list, report it (see below) rather than
opening a public change that quotes it.

## Reporting a problem

Report problems through the issue tracker of the site that hosts this repository. If there is none, or if
the report contains something that should not be public, write to admin@swg.ninja.

A useful report contains:

- the commit you built, the build configuration (Debug or Release) and the compiler version;
- the Windows version and the graphics adapter;
- what you did, what you expected and what happened; for a problem in the game, the planet or zone and the
  steps that lead to it;
- which server software you were connected to, if any;
- the relevant part of the client log. The log is `SwgClient_recon.log` next to the executable, or the file
  given with `--log-file`; the log of the run before is kept beside it with the extension `.previous`. Look
  for lines that contain `FATAL`, `WARNING` or `UNIMPLEMENTED` shortly before the problem;
- for a crash, the crash report text file (`.txt`) that the client writes next to the log.

Before you attach anything, read it. A log can contain your account name, character names and the address
of the server you used. Do not post a crash dump (`.mdmp`) in public: it is an image of the memory of the
process and can contain your password. Never include a password in a report.

Reports of the form "the original client does this differently" are welcome and are the most valuable kind.
Say how you observed the behaviour of the original, so that it can be confirmed.

This project is a reconstruction for use with the user's own copy of the game. Problems with a game
installation itself, with obtaining one, or with a particular server are outside its scope.
