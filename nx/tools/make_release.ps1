<#
Return to Castle NX - build and package a release (docs/RELEASING.md).

    powershell -File nx/tools/make_release.ps1 -Version 0.1.0

Refuses to run with uncommitted changes, or when -Version differs from
APP_VERSION in nx/Makefile. Rebuilds from clean, then makes release/v<version>/:
  return-to-castle-nx-v<version>.zip        extract to the SD card's root:
      switch/return-to-castle-nx.nro
      return-to-castle/main/PUT-YOUR-GAME-FILES-HERE.txt
  return-to-castle-nx-v<version>-debug.zip  the ELF, for reading crash offsets
  SHA256SUMS.txt
  notes.md                                  this version's CHANGELOG section
Publishing (tag, GitHub release) is a separate step: docs/RELEASING.md.
#>
param(
    [Parameter(Mandatory = $true)][string]$Version
)

$ErrorActionPreference = "Stop"
$repo = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$bash = "C:\devkitPro\msys2\usr\bin\bash.exe"
if (-not (Test-Path $bash)) { Write-Error "devkitPro MSYS2 not found at $bash"; exit 3 }

Push-Location $repo
try {
    $dirty = git status --porcelain
    if ($dirty) { Write-Error "uncommitted changes: commit them first`n$dirty"; exit 1 }
    $mk = Select-String -Path "nx\Makefile" -Pattern '^APP_VERSION\s*:=\s*(\S+)'
    $mkVersion = $mk.Matches[0].Groups[1].Value
    if ($mkVersion -ne $Version) { Write-Error "nx/Makefile has APP_VERSION $mkVersion, not $Version"; exit 1 }
    $commit = (git rev-parse --short=8 HEAD).Trim()

    $log = Get-Content "CHANGELOG.md" -Raw -Encoding UTF8
    $m = [regex]::Match($log, "(?ms)^## v$([regex]::Escape($Version))\b.*?(?=^## |\z)")
    if (-not $m.Success) { Write-Error "CHANGELOG.md has no '## v$Version' section"; exit 1 }
}
finally { Pop-Location }

# Clean build with the version in the log's first line.
$repoUnix = '/' + $repo.Substring(0, 1).ToLower() + ($repo.Substring(2) -replace '\\', '/')
$env:MSYSTEM = "MSYS"
& $bash -lc "cd '$repoUnix' && export DEVKITPRO=/opt/devkitpro && make -C nx clean >/dev/null && make -C nx -j8 APP_VERSION=$Version NX_VERSION=v$Version-$commit"
if ($LASTEXITCODE -ne 0) { Write-Error "build failed"; exit 1 }

$nro = Join-Path $repo "release\return-to-castle-nx.nro"
$elf = Join-Path $repo "release\return-to-castle-nx.elf"
$out = Join-Path $repo "release\v$Version"
if (Test-Path $out) { Remove-Item $out -Recurse -Force }
$stage = Join-Path $out "stage"
New-Item -ItemType Directory -Force (Join-Path $stage "switch"), (Join-Path $stage "return-to-castle\main") | Out-Null
Copy-Item $nro (Join-Path $stage "switch\return-to-castle-nx.nro")
Set-Content -Path (Join-Path $stage "return-to-castle\main\PUT-YOUR-GAME-FILES-HERE.txt") -Encoding ascii -Value @(
    "Copy the game's files here, from the Main folder of your PC install of",
    "Return to Castle Wolfenstein (disc, GOG or Steam, with the latest patch):",
    "",
    "  pak0.pk3  sp_pak1.pk3  sp_pak2.pk3  sp_pak3.pk3  (and sp_pak4.pk3 if you have it)",
    "",
    "Then start the game by title override: hold R while opening any game on the",
    "HOME menu, and choose Return to Castle NX in the Homebrew Menu.",
    "You can delete this file."
)

# Zip with '/' in entry names: Windows PowerShell's Compress-Archive writes '\',
# which other unzippers (macOS, Linux, phones) take as part of a file name.
Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
function New-ReleaseZip([string]$from, [string]$to) {
    $archive = [IO.Compression.ZipFile]::Open($to, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($f in Get-ChildItem $from -Recurse -File) {
            $name = $f.FullName.Substring($from.Length + 1) -replace '\\', '/'
            [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $f.FullName, $name, [IO.Compression.CompressionLevel]::Optimal)
        }
    }
    finally { $archive.Dispose() }
}

$zip = Join-Path $out "return-to-castle-nx-v$Version.zip"
$dbg = Join-Path $out "return-to-castle-nx-v$Version-debug.zip"
New-ReleaseZip $stage $zip
$dbgStage = Join-Path $out "debug"
New-Item -ItemType Directory -Force $dbgStage | Out-Null
Copy-Item $elf (Join-Path $dbgStage "return-to-castle-nx-v$Version.elf")
New-ReleaseZip $dbgStage $dbg
Remove-Item $stage, $dbgStage -Recurse -Force

$sums = foreach ($f in @($zip, $dbg)) { "{0}  {1}" -f (Get-FileHash $f -Algorithm SHA256).Hash.ToLower(), (Split-Path $f -Leaf) }
Set-Content -Path (Join-Path $out "SHA256SUMS.txt") -Value $sums -Encoding ascii
$notes = $m.Value -replace "(?m)^## .*\r?\n", ""
# Release notes do not resolve relative links: point them at the tag's files.
$notes = [regex]::Replace($notes, '\]\((?!https?:)([^)]+)\)', "](https://github.com/g-brrzzn/return-to-castle-nx/blob/v$Version/`$1)")
# UTF-8 without a BOM (Windows PowerShell's -Encoding utf8 writes one, and it shows in the release text).
[IO.File]::WriteAllText((Join-Path $out "notes.md"), $notes.Trim(), (New-Object Text.UTF8Encoding $false))

Write-Host "Release v$Version ready in $out (commit $commit)"
Get-ChildItem $out | ForEach-Object { "{0,10:N0}  {1}" -f $_.Length, $_.Name }
Get-Content (Join-Path $out "SHA256SUMS.txt")
