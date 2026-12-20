<#
Return to Castle NX - stage a console test session (after recomp-playbook
tools/stage_console.py).

    powershell -File nx/test/stage_console.ps1 -Label kit1 [-Pgo]

-Pgo builds with the merged profile (make -C nx PGO=use, docs/BUILDING.md).

Builds the app with the label in its version (the log's first line shows it),
then makes release/console-<label>/:
  sd/switch/return-to-castle-nx.nro         copy sd/ to the card's root
  sd/return-to-castle/env.txt               the session (nx/test/console)
  LEIA-ME.txt                               the steps for the tester
  pc/return-to-castle-nx.elf                kept here, never on the card:
                                            crash offsets are read against it
  manifest.txt                              SHA-256 of every file

Refuses to reuse a label whose ELF differs (two builds must not share a label).
#>
param(
    [Parameter(Mandatory = $true)][string]$Label,
    [switch]$Pgo
)

$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$kit = Join-Path $repo "release\console-$Label"
$bash = "C:\devkitPro\msys2\usr\bin\bash.exe"
if (-not (Test-Path $bash)) { Write-Error "devkitPro MSYS2 not found at $bash"; exit 3 }

# Build with the label in the version. nx_main.o holds the version string and
# does not depend on it, so rebuild it.
$buildDir = if ($Pgo) { "build-nx-pgo" } else { "build-nx" }
$pgoArg = if ($Pgo) { " PGO=use" } else { "" }
Remove-Item (Join-Path $repo "SP\$buildDir\release-switch-aarch64\client\nx_main.o") -ErrorAction SilentlyContinue
$repoUnix = '/' + $repo.Path.Substring(0, 1).ToLower() + ($repo.Path.Substring(2) -replace '\\', '/')
$env:MSYSTEM = "MSYS"
& $bash -lc "cd '$repoUnix' && export DEVKITPRO=/opt/devkitpro && make -C nx -j8$pgoArg APP_VERSION=0.1.0-$Label NX_VERSION=$Label-`$(git describe --always --dirty)"
if ($LASTEXITCODE -ne 0) { Write-Error "build failed"; exit 1 }

$nro = Join-Path $repo "release\return-to-castle-nx.nro"
$elf = Join-Path $repo "release\return-to-castle-nx.elf"
if ((Get-Item $nro).LastWriteTime -lt (Get-Item $elf).LastWriteTime.AddSeconds(-5)) {
    Write-Error "the NRO is older than its ELF"; exit 1
}

$keptElf = Join-Path $kit "pc\return-to-castle-nx.elf"
if (Test-Path $keptElf) {
    if ((Get-FileHash $keptElf).Hash -ne (Get-FileHash $elf).Hash) {
        Write-Error "label '$Label' already has a different ELF; use a new label"; exit 1
    }
}

New-Item -ItemType Directory -Force (Join-Path $kit "sd\switch"), (Join-Path $kit "sd\return-to-castle"), (Join-Path $kit "pc") | Out-Null
Copy-Item $nro (Join-Path $kit "sd\switch\return-to-castle-nx.nro") -Force
Copy-Item (Join-Path $PSScriptRoot "console\env.txt") (Join-Path $kit "sd\return-to-castle\env.txt") -Force
Copy-Item (Join-Path $PSScriptRoot "console\LEIA-ME.txt") (Join-Path $kit "LEIA-ME.txt") -Force
Copy-Item $elf $keptElf -Force

$manifest = Get-ChildItem $kit -Recurse -File | Where-Object { $_.Name -ne "manifest.txt" } | ForEach-Object {
    "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.FullName.Substring($kit.Length + 1)
}
Set-Content -Path (Join-Path $kit "manifest.txt") -Value (@("label $Label", "built $(Get-Date -Format s)") + $manifest) -Encoding ascii

Write-Host "Kit ready: $kit"
Get-Content (Join-Path $kit "manifest.txt")
