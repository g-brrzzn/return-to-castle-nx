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

Exit code: 0 when the game reached [RTC-EXIT] with no [RTC-CRASH]/[RTC-ERROR],
1 otherwise. The emulator proves "nothing broke", never speed.
#>
param(
    [Parameter(Mandatory = $true)][string]$Test,
    [string]$Emu = "",
    [string]$GameDir = "",
    [int]$Secs = 90
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..\..")
if (-not $Emu) { $Emu = Join-Path $repo "_work\emu\ryubing-1.3.3" }
$exe = Join-Path $Emu "Ryujinx.exe"
$testDir = Join-Path $PSScriptRoot $Test
$nroSrc = Join-Path $repo "release\return-to-castle-nx.nro"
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
}

$logDir = Join-Path $Emu "portable\Logs"
$before = @(Get-ChildItem $logDir -ErrorAction SilentlyContinue | ForEach-Object FullName)
$nro = Join-Path $sd "switch\return-to-castle-nx.nro"
$emuArgs = @('--no-gui', '--disable-docked-mode', '--skip-user-profiles-manager', '--ignore-controller-applet',
    '--ignore-missing-services', '--graphics-backend', 'OpenGl', '--vsync-mode', 'Unbounded', '--input-id-1', '0',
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
if ($result -eq "exit" -and $text -notmatch "\[RTC-CRASH\]|\[RTC-ERROR\]") { exit 0 }
exit 1
