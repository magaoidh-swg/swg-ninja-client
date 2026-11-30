# Start the machine-wide sccache server if it is not running: scripts\setup\Start-SccacheServer.ps1 [-Root <checkout>] [-Stop] [-Quiet]
#   - settings (port 4411, cache directory, size cap, idle timeout, error-level log file) come from Sccache-Env.ps1;
#   - before a start it rotates the server log (over 10 MB -> .1, .1 -> .2; at most 2 old copies);
#   - no-op when sccache is not installed in tools\bin\sccache (prints "sccache: not installed");
#   - idempotent: a running server on the port answers --show-stats and is left alone;
#   - otherwise "sccache --start-server": sccache's own detached launch (no console window, no inherited pipes: this call returns at once,
#     the server outlives it).  Never Start-Process / cmd start / Invoke-Item.
#   - health check: --show-stats must answer afterwards, else the script throws (and prints the tail of the server log).
#   - -Stop: sccache --stop-server (prints the final stats).  Builds still running against the server fail; only stop it when idle.
# Build.ps1 calls it before every build; it costs ~0.1 s when the server is already up.
[CmdletBinding()]
param([string]$Root, [switch]$Stop, [switch]$Quiet)
$ErrorActionPreference = 'Stop'
if (-not $Root) { $Root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path }
. (Join-Path $PSScriptRoot 'Sccache-Env.ps1')
$bin = $env:SWG_BIN
if (-not $bin) {
    $bin = Join-Path $Root 'tools\bin'
    if (-not (Test-Path (Join-Path $bin 'sccache'))) {
        $common = git -C $Root rev-parse --path-format=absolute --git-common-dir 2>$null
        if ($LASTEXITCODE -eq 0 -and $common) { $bin = Join-Path (Split-Path ("$common".Trim() -replace '/', '\') -Parent) 'tools\bin' }
    }
}
$exe = Get-SwgSccache $Root $bin
if (-not (Test-SwgSccacheReal $exe)) {
    if (-not $Quiet) { "sccache: not installed; no server needed" }
    return
}

function Get-Stats { $o = & $exe --show-stats 2>&1; return @{ ok = ($LASTEXITCODE -eq 0 -and "$o" -match 'Compile requests'); text = $o } }
# --show-stats would START a server when none answers; probe the port first so the start always goes through --start-server below.
function Test-Port {
    try { $c = [Net.Sockets.TcpClient]::new(); $c.Connect('127.0.0.1', [int]$env:SCCACHE_SERVER_PORT); $c.Close(); return $true } catch { return $false }
}

if ($Stop) {
    if (Test-Port) { & $exe --stop-server 2>&1 | Out-Host } else { "sccache: no server on port $env:SCCACHE_SERVER_PORT" }
    return
}
if (Test-Port) {
    $s = Get-Stats
    if ($s.ok) { if (-not $Quiet) { "sccache: server up on port $env:SCCACHE_SERVER_PORT ($exe)" }; return }
    throw "sccache: port $env:SCCACHE_SERVER_PORT is open but does not answer --show-stats: $($s.text)"
}
New-Item -ItemType Directory -Force $env:SCCACHE_DIR | Out-Null
# Rotate the server log before a start (no server holds it now): over 10 MB -> .1 (an older .1 -> .2; at most 2 old copies).
$log = $env:SCCACHE_ERROR_LOG
if ($log -and (Test-Path -LiteralPath $log) -and (Get-Item -LiteralPath $log).Length -gt 10MB) {
    try {
        if (Test-Path -LiteralPath "$log.1") { Move-Item -LiteralPath "$log.1" -Destination "$log.2" -Force }
        Move-Item -LiteralPath $log -Destination "$log.1" -Force
    } catch { Write-Warning "sccache: could not rotate $log ($_)" }
}
$o = & $exe --start-server 2>&1
if ($LASTEXITCODE -ne 0 -and -not (Test-Port)) {
    $tail = Get-Content -LiteralPath $env:SCCACHE_ERROR_LOG -Tail 20 -ErrorAction SilentlyContinue
    throw "sccache: --start-server failed ($LASTEXITCODE): $o`n$($tail -join "`n")"
}
$s = Get-Stats
if (-not $s.ok) { throw "sccache: server started but --show-stats fails: $($s.text)" }
if (-not $Quiet) { "sccache: server started on port $env:SCCACHE_SERVER_PORT, cache $env:SCCACHE_DIR ($env:SCCACHE_CACHE_SIZE), log $env:SCCACHE_ERROR_LOG" }
