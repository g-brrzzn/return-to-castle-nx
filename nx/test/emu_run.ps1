<#
Return to Castle NX - one run in Ryubing (Ryujinx fork), headless.

Copies release/return-to-castle-nx.nro and a test's files to the emulated SD
card, starts Ryubing, stops when the game logs [RTC-EXIT], crashes, or the
time limit passes, and prints the game's log lines.

    powershell -File nx/test/emu_run.ps1 -Test h0
    powershell -File nx/test/emu_run.ps1 -Test smoke -GameDir D:\path\to\RTCW\Main -Secs 240

  -Test     a folder under nx/test/ with env.txt and optional data folders
  -Emu      the portable Ryubing folder (default: _work/emu/ryubing-1.3.3)
  -GameDir  your own RTCW "Main" folder; linked (junction) as main/, never copied
  -Secs     time limit for the whole run
  -Docked   run in docked (TV) mode instead of handheld
  -ExtraArgs  appended to the test's RTC_ARGS, e.g. "+devmap assault"
  -KeepHome   keep the previous run's config and saves (with -GameDir)
  -Env        "KEY=VALUE;KEY=VALUE" lines that replace (or add to) the test's
              env.txt, e.g. "RTC_AUTO_EXIT_SECS=600;RTC_ERROR_DIALOG=0"
  -Nro        another build to run (default release/return-to-castle-nx.nro),
              e.g. a console kit's sd/switch/return-to-castle-nx.nro
  -Graphics   the emulator's graphics backend: OpenGl (default) or Vulkan
  -Memory     the emulator's memory manager mode, e.g. SoftwarePageTable or
              HostMapped (default: the one in its Config.json)

Exit code: 0 when the game reached [RTC-EXIT] with no [RTC-CRASH]/[RTC-ERROR],
1 otherwise. The emulator proves "nothing broke", never speed.
#>
param(
    [Parameter(Mandatory = $true)][string]$Test,
    [string]$Emu = "",
    [string]$GameDir = "",
    [int]$Secs = 90,
    [switch]$Docked,
    [string]$ExtraArgs = "",
    [switch]$KeepHome,
    [string]$Env = "",
    [string]$Nro = "",
    [ValidateSet("OpenGl", "Vulkan")][string]$Graphics = "OpenGl",
    [ValidateSet("", "SoftwarePageTable", "HostMapped", "HostMappedUnsafe")][string]$Memory = ""
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..\..")
if (-not $Emu) { $Emu = Join-Path $repo "_work\emu\ryubing-1.3.3" }
$exe = Join-Path $Emu "Ryujinx.exe"
$testDir = Join-Path $PSScriptRoot $Test
$nroSrc = if ($Nro) { $Nro } else { Join-Path $repo "release\return-to-castle-nx.nro" }
foreach ($p in @($exe, $testDir, $nroSrc)) { if (-not (Test-Path $p)) { Write-Error "not found: $p"; exit 3 } }

$sd = Join-Path $Emu "portable\sdcard"
$data = Join-Path $sd "return-to-castle"
New-Item -ItemType Directory -Force (Join-Path $sd "switch"), $data | Out-Null
Copy-Item $nroSrc (Join-Path $sd "switch\return-to-castle-nx.nro") -Force

# The test's env.txt and data folders; anything else on the card is left alone.
Get-ChildItem $testDir | ForEach-Object {
    $dest = Join-Path $data $_.Name
    if ($_.PSIsContainer) {
        if (Test-Path $dest) { Remove-Item $dest -Recurse -Force }
        Copy-Item $_.FullName $dest -Recurse
    } else {
        Copy-Item $_.FullName $dest -Force
    }
}

if ($GameDir) {
    $main = Join-Path $data "main"
    if (Test-Path $main) {
        $item = Get-Item $main -Force
        if ($item.LinkType -ne "Junction") { Write-Error "$main exists and is not a junction; not touching it"; exit 3 }
        $item.Delete()
    }
    New-Item -ItemType Junction -Path $main -Target (Resolve-Path $GameDir) | Out-Null
    # The engine writes configs and saves to fs_homepath. Keep them on the
    # emulated card, never through the junction into your own game folder,
    # and start each run from a fresh config unless -KeepHome.
    $testHome = Join-Path $data "testhome"
    if ((Test-Path $testHome) -and -not $KeepHome) { Remove-Item $testHome -Recurse -Force }
    $ExtraArgs = "+set fs_homepath sdmc:/return-to-castle/testhome $ExtraArgs"
}

if ($Env) {
    $envFile = Join-Path $data "env.txt"
    $lines = @(Get-Content $envFile)
    foreach ($pair in ($Env -split ';')) {
        if (-not $pair) { continue }
        $key = ($pair -split '=', 2)[0]
        if ($lines -match "^$key=") {
            $lines = $lines | ForEach-Object { if ($_ -match "^$key=") { $pair } else { $_ } }
        } else {
            $lines += $pair
        }
    }
    Set-Content -Path $envFile -Value $lines -Encoding ascii
}

if ($ExtraArgs) {
    $envFile = Join-Path $data "env.txt"
    $lines = @(Get-Content $envFile)
    if ($lines -match '^RTC_ARGS=') {
        $lines = $lines | ForEach-Object { if ($_ -match '^RTC_ARGS=') { "$_ $ExtraArgs" } else { $_ } }
    } else {
        $lines += "RTC_ARGS=$ExtraArgs"
    }
    Set-Content -Path $envFile -Value $lines -Encoding ascii
}

# A run that never starts must not report the previous run's log.
$gameLog = Join-Path $data "logs\return-to-castle-nx.log"
if (Test-Path $gameLog) { Remove-Item $gameLog -Force }

$logDir = Join-Path $Emu "portable\Logs"
$before = @(Get-ChildItem $logDir -ErrorAction SilentlyContinue | ForEach-Object FullName)
$nro = Join-Path $sd "switch\return-to-castle-nx.nro"
# Ryubing is docked unless told otherwise; it has no "docked" option.
$emuArgs = @('--no-gui')
if (-not $Docked) { $emuArgs += '--disable-docked-mode' }
if ($Memory) { $emuArgs += @('--memory-manager-mode', $Memory) }
$emuArgs += @('--skip-user-profiles-manager', '--ignore-controller-applet',
    '--ignore-missing-services', '--graphics-backend', $Graphics, '--vsync-mode', 'Unbounded', '--input-id-1', '0',
    "`"$nro`"")
$proc = Start-Process -FilePath $exe -ArgumentList $emuArgs -WorkingDirectory $Emu -PassThru

$deadline = (Get-Date).AddSeconds($Secs)
$emuLog = $null
$result = "timeout"
while ((Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 500
    if (-not $emuLog) {
        $emuLog = Get-ChildItem $logDir -ErrorAction SilentlyContinue | Where-Object { $before -notcontains $_.FullName } |
            Sort-Object LastWriteTime -Descending | Select-Object -First 1
    }
    if ($proc.HasExited) { $result = "emulator closed"; break }
    if ($emuLog) {
        $text = Get-Content $emuLog.FullName -Raw -ErrorAction SilentlyContinue
        if ($text -match "\[RTC-CRASH\] end|InvalidAccessHandler|Unhandled exception") { $result = "crash"; Start-Sleep 1; break }
        if ($text -match "\[RTC-EXIT\]") { $result = "exit"; Start-Sleep 1; break }
    }
}
if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force }

$gameLog = Join-Path $data "logs\return-to-castle-nx.log"
Write-Host "==== result: $result"
Write-Host "==== emulator log: $($emuLog.FullName)"
Write-Host "==== game log: $gameLog"
if (Test-Path $gameLog) { Get-Content $gameLog }

if ($emuLog) {
    $emuErrors = Select-String -Path $emuLog.FullName -Pattern '\|E\||\|C\|' |
        Where-Object { $_.Line -notmatch 'TimeZoneBinary|disable the cursor' }
    if ($emuErrors) {
        Write-Host "==== emulator errors"
        $emuErrors | ForEach-Object { $_.Line }
    }
}

$text = if (Test-Path $gameLog) { Get-Content $gameLog -Raw } else { "" }

# Summary: the lines a reviewer looks at first.
Write-Host "==== summary"
Write-Host "result: $result"
$levels = [regex]::Matches($text, '\[RTC-LEVEL\] (\S+)') | ForEach-Object { $_.Groups[1].Value }
Write-Host ("levels reached ({0}): {1}" -f @($levels).Count, ($levels -join ' '))
$fps = [regex]::Matches($text, '\[perf\] \S+ fps ([\d.]+)') | ForEach-Object { [double]$_.Groups[1].Value }
if (@($fps).Count) {
    $sorted = @($fps | Sort-Object)
    Write-Host ("perf samples: {0}, median fps {1} (emulator: not a speed measure)" -f $sorted.Count, $sorted[[int]($sorted.Count / 2)])
}
foreach ($kind in 'RTC-ERROR', 'RTC-CRASH', 'RTC-STALL\] no frame', 'RTC-HITCH', 'RTC-PAD\] error', 'RTC-CMD\] error') {
    $n = ([regex]::Matches($text, "\[$kind")).Count
    if ($n) { Write-Host "$($kind -replace '\\', '') lines: $n" }
}

if ($result -eq "exit" -and $text -notmatch "\[RTC-CRASH\]|\[RTC-ERROR\]") { exit 0 }
exit 1
