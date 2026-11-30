# Dot-source: . .\scripts\setup\Sccache-Env.ps1
# Compiler cache (sccache) settings shared by Enter-DevEnv.ps1 and Start-SccacheServer.ps1.  sccache is optional: without it the build
# compiles directly (scripts\setup\Install-Toolchain.ps1 -Sccache installs it; cmake -DSWG_USE_SCCACHE=OFF ignores an installed one).
#
# ONE sccache server (fixed port) on ONE cache directory serves every checkout and worktree of this repository on the machine.  The server
# reads SCCACHE_DIR, SCCACHE_CACHE_SIZE, SCCACHE_IDLE_TIMEOUT and the log settings once, when it starts; every client gets the same values
# from this file, so it does not matter which build (or Start-SccacheServer.ps1) happens to start it.
#
# Two environment variables change the defaults.  Set them for the user account, not for one shell, so that every build sees the same values:
#   SWG_SCCACHE_DIR    the cache directory (default: %LOCALAPPDATA%\SwgClientBuild\sccache, or the same folder under the temporary
#                      directory when LOCALAPPDATA is not set).  A directory that the virus scanner does not scan on every access makes
#                      the cache faster.
#   SWG_SCCACHE_SIZE   the size cap of the cache (default: 40G)
#
# Path-stable keys: a checkout hits ONLY entries compiled in the same checkout path.
#  - NO SCCACHE_BASEDIRS: CMake definitions bake absolute checkout paths into objects, and some tests use __FILE__ to find their data; with
#    the root stripped, one checkout would get another's objects.
#  - Even WITHOUT BASEDIRS sccache shares most MSVC entries between two paths (the files whose preprocessed text holds no path).  Those
#    objects carry the OTHER checkout's object path (S_OBJNAME) and, in Debug (/Z7), its source paths in the debug info.  So
#    Enter-DevEnv.ps1 sets SCCACHE_C_CUSTOM_CACHE_BUSTER = the checkout root: sccache hashes it from the CLIENT's environment, so each
#    path gets its own keys.
#
# NEVER run sccache under another file name (a copy called sccache.real.exe, for example): sccache then treats its own name as a compiler
# and starts a server that probes "sccache.real.exe -vV", which is again a compile ... an endless chain of processes.
# (No param block: dot-sourcing would overwrite the caller's variables of the same name.)

$env:SCCACHE_SERVER_PORT  = '4411'
$env:SCCACHE_DIR          = if ($env:SWG_SCCACHE_DIR) { $env:SWG_SCCACHE_DIR } elseif ($env:LOCALAPPDATA) { Join-Path $env:LOCALAPPDATA 'SwgClientBuild\sccache' } else { Join-Path ([IO.Path]::GetTempPath()) 'SwgClientBuild\sccache' }
$env:SCCACHE_CACHE_SIZE   = if ($env:SWG_SCCACHE_SIZE) { $env:SWG_SCCACHE_SIZE } else { '40G' }   # hard cap: sccache evicts least-recently-used entries above it
$env:SCCACHE_IDLE_TIMEOUT = '10800'                                          # server exits after 3 h without requests
# Server log: error level only, next to the cache directory.  Start-SccacheServer.ps1 rotates it before each start (over 10 MB -> .1,
# .1 -> .2, at most 2 old copies), so it cannot grow without bound across restarts.  A server is the only writer; at error level it writes
# a line per failure, not per compile.
$env:SCCACHE_ERROR_LOG    = $env:SCCACHE_DIR.TrimEnd('\', '/') + '-server.log'
$env:SCCACHE_LOG          = 'error'
Remove-Item Env:SCCACHE_BASEDIRS -ErrorAction SilentlyContinue
Remove-Item Env:SCCACHE_NO_DAEMON -ErrorAction SilentlyContinue
Remove-Item Env:SCCACHE_START_SERVER -ErrorAction SilentlyContinue

# The launcher of a checkout: its own tools\bin\sccache\sccache.exe if present, else the one of the shared tools\bin directory (the one
# Enter-DevEnv.ps1 uses).  CMakeLists.txt uses the same order.
function Get-SwgSccache([string]$CheckoutRoot, [string]$SharedBin) {
    foreach ($d in @((Join-Path $CheckoutRoot 'tools\bin\sccache'), (Join-Path $SharedBin 'sccache'))) {
        $p = Join-Path $d 'sccache.exe'
        if ($d -and (Test-Path -LiteralPath $p)) { return $p }
    }
    return $null
}

# True if $Exe is sccache (it prints "sccache <version>" for "--version").
# Only ever called on a file named sccache.exe (see the warning above).
function Test-SwgSccacheReal([string]$Exe) {
    if (-not $Exe -or (Split-Path $Exe -Leaf) -ne 'sccache.exe') { return $false }
    $v = & $Exe --version 2>$null
    return ("$v" -match '^sccache \d')
}
