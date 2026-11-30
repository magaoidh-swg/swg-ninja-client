# Dot-source: . .\scripts\setup\Sccache-Env.ps1
# Compiler cache (sccache) settings shared by Enter-DevEnv.ps1 and Start-SccacheServer.ps1.
#
# sccache is optional.  It is used when tools\bin\sccache\sccache.exe exists (Install-Toolchain.ps1 puts it there unless it is called with
# -NoSccache) and the CMake option SWG_USE_SCCACHE is ON (Configure.ps1 / Build.ps1 -NoSccache turn it off).
#
# User settings (environment variables, read when this file is dot-sourced; both are optional):
#   SWG_SCCACHE_DIR    the cache directory.  Default: %LOCALAPPDATA%\SwgClient\sccache.  Compiling is faster when the virus scanner
#                      does not scan this directory.
#   SWG_SCCACHE_SIZE   the size limit of the cache.  Default: 40G.  sccache evicts the least recently used entries above it.
#
# ONE sccache server (fixed port) on ONE cache directory serves every checkout and worktree of this project on the machine.  The server
# reads SCCACHE_DIR, SCCACHE_CACHE_SIZE, SCCACHE_IDLE_TIMEOUT and the log settings once, when it starts; every client gets the same values
# from this file, so it does not matter which build (or Start-SccacheServer.ps1) happens to start it.  A changed setting takes effect
# after Start-SccacheServer.ps1 -Stop.
#
# Path-stable keys: a checkout hits ONLY entries compiled in the same checkout path.
#  - NO SCCACHE_BASEDIRS: objects can hold absolute checkout paths (some sources use __FILE__, for example to find test data next to the
#    source).  With the root stripped from the key, one checkout would get another checkout's objects.
#  - Even WITHOUT BASEDIRS sccache 0.18 shares most MSVC entries between two paths (the files whose preprocessed text holds no path).
#    Those objects carry the OTHER checkout's object path (S_OBJNAME) and, in Debug (/Z7), its source paths in the debug info.  So
#    Enter-DevEnv.ps1 sets SCCACHE_C_CUSTOM_CACHE_BUSTER = the checkout root: sccache hashes it from the CLIENT's environment, so each
#    path gets its own keys.
#  A worktree that is created again at the same path hits what was compiled there before.
#
# NEVER run the sccache binary under another file name (e.g. a copy named sccache.real.exe): sccache then treats its own name as a
# compiler and starts a server that probes "sccache.real.exe -vV", which is again a compile: an endless storm of processes.
# (No param block: dot-sourcing would overwrite the caller's variables of the same name.)

$env:SCCACHE_SERVER_PORT  = '4411'
$env:SCCACHE_DIR          = if ($env:SWG_SCCACHE_DIR) { $env:SWG_SCCACHE_DIR } else { Join-Path $env:LOCALAPPDATA 'SwgClient\sccache' }
$env:SCCACHE_CACHE_SIZE   = if ($env:SWG_SCCACHE_SIZE) { $env:SWG_SCCACHE_SIZE } else { '40G' }
$env:SCCACHE_IDLE_TIMEOUT = '10800'                                          # server exits after 3 h without requests
# Server log: error level only.  Start-SccacheServer.ps1 rotates it before each start (over 10 MB -> .1, .1 -> .2, at most 2 old copies),
# so it cannot grow without bound across restarts.  A server is the only writer; at error level it writes a line per failure, not per compile.
$env:SCCACHE_ERROR_LOG    = $env:SCCACHE_DIR.TrimEnd('\', '/') + '-server.log'
$env:SCCACHE_LOG          = 'error'
Remove-Item Env:SCCACHE_BASEDIRS -ErrorAction SilentlyContinue
Remove-Item Env:SCCACHE_NO_DAEMON -ErrorAction SilentlyContinue
Remove-Item Env:SCCACHE_START_SERVER -ErrorAction SilentlyContinue

# The launcher of a checkout: its own tools\bin\sccache\sccache.exe if present, else the shared one (main checkout's tools\bin).
# CMakeLists.txt uses the same order.
function Get-SwgSccache([string]$CheckoutRoot, [string]$SharedBin) {
    foreach ($d in @((Join-Path $CheckoutRoot 'tools\bin\sccache'), (Join-Path $SharedBin 'sccache'))) {
        $p = Join-Path $d 'sccache.exe'
        if ($d -and (Test-Path -LiteralPath $p)) { return $p }
    }
    return $null
}

# True if $Exe is a working sccache (prints "sccache <version>" for "--version").
# Only ever called on a file named sccache.exe (see the warning above).
function Test-SwgSccacheReal([string]$Exe) {
    if (-not $Exe -or (Split-Path $Exe -Leaf) -ne 'sccache.exe') { return $false }
    $v = & $Exe --version 2>$null
    return ("$v" -match '^sccache \d')
}
