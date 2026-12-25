# street12-nx (2026-11-28): the console package (docs/rebasing-a-port-prompt.md, step 10), from the base's
# tools/package_switch.ps1 (katamari-nx's), with FIFA Street's names. Written into this worktree's out\packages:
#   out\packages\<date>_<time>_<name>\
#     COPY_TO_SD_test\switch\street12-nx-ultimate\    the TEST install, beside the player's (nothing of it is touched):
#                                                     street12-nx-ultimate.nro, street12-nx.toml (the isolated test
#                                                     toml: the game files read from sdmc:/switch/street12-nx/GameData,
#                                                     its own profiles, cache and logs), configs\ (every toml), the
#                                                     prebuilt DKSH shader cache when there is one
#     COPY_TO_SD_release_layout\switch\street12-nx\   the same NRO under the last release's folder and name
#                                                     (street12-nx.nro, configs\): only for after the console test, when
#                                                     you decide to replace the release; keep the old NRO first
#     street12-nx.elf                                 the unstripped ELF of this NRO (a console profile maps to it)
#     source_<commit>.tgz                             git archive of the commit (no game data, no generated code)
#     README.txt, PACKAGE_NOTES.txt
# Never game data: the test install reads the player's GameData, and the release layout sits beside it. Never into git.
#   powershell -File tools/package_switch.ps1 -Name rebase1 [-Build app\out\switch] [-Notes <file>]
param([string]$Name = "package", [string]$Build = "app\out\switch", [string]$Notes = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$drive = (Split-Path -Qualifier $root).TrimEnd(':')
$free = (Get-PSDrive $drive).Free / 1GB
if ($free -lt 2) { throw ("{0}: has {1:N1} GB free: not packaging (stop and say so)" -f $drive, $free) }
$b = Join-Path $root $Build
$nro = Join-Path $b "renut.nro"
$elf = Join-Path $b "renut"
if (-not (Test-Path $nro)) { throw "no NRO at $nro" }
$dist = Join-Path $root "dist\switch\street12-nx"
& (Join-Path $env:REX_PYTHON_DIR "python.exe") -I (Join-Path $PSScriptRoot "make_street12_tomls.py") --out $dist | Out-Null
if ($LASTEXITCODE -ne 0) { throw "make_street12_tomls.py failed" }
$stamp = Get-Date -Format "yyyy-MM-dd_HHmm"
$out = Join-Path $root "out\packages\${stamp}_$Name"
$test = Join-Path $out "COPY_TO_SD_test\switch\street12-nx-ultimate"
$rel = Join-Path $out "COPY_TO_SD_release_layout\switch\street12-nx"
New-Item -ItemType Directory -Force (Join-Path $test "configs"), (Join-Path $rel "configs") | Out-Null
Copy-Item $nro (Join-Path $test "street12-nx-ultimate.nro")
Copy-Item $nro (Join-Path $rel "street12-nx.nro")
# The one toml the NRO reads: street12-nx.toml beside it (src/street12_game.h kConfigFileName).
Copy-Item (Join-Path $dist "street12-nx_isolated.toml") (Join-Path $test "street12-nx.toml")
Copy-Item (Join-Path $dist "street12-nx.toml") (Join-Path $rel "street12-nx.toml")
foreach ($d in @($test, $rel)) { Copy-Item (Join-Path $dist "*.toml") (Join-Path $d "configs") }
# street12-nx (2026-12-05): the predicted, compressed (v2) cache when it is there (ports 509-510), copied in as
# deko3d_shaders.bin; else the captured one.
$cache = Join-Path $root "out\deko3d_shaders\deko3d_shaders_v2_predicted.bin"
if (-not (Test-Path $cache)) { $cache = Join-Path $root "out\deko3d_shaders\deko3d_shaders.bin" }
if (Test-Path $cache) {
    Copy-Item $cache (Join-Path $test "deko3d_shaders.bin"); Copy-Item $cache (Join-Path $rel "deko3d_shaders.bin")
}
# street12-nx (2026-12-05): the Switch polish: the button prompts and controller pictures (textures\replace) and the
# text's Switch names (street12_locale_rules.txt), beside the NRO.
foreach ($d in @($test, $rel)) {
    Copy-Item (Join-Path $dist "street12_locale_rules.txt") $d
    New-Item -ItemType Directory -Force (Join-Path $d "textures\replace") | Out-Null
    Copy-Item (Join-Path $dist "textures\replace\*.dds") (Join-Path $d "textures\replace")
}
if (Test-Path $elf) { Copy-Item $elf (Join-Path $out "street12-nx.elf") }
Copy-Item (Join-Path $root "dist\switch\README.txt") $out
if ($Notes) { Copy-Item $Notes (Join-Path $out "PACKAGE_NOTES.txt") }
Push-Location $root
try {
    $sha = (& git rev-parse --short=12 HEAD).Trim()
    & git archive --format=tar.gz -o (Join-Path $out "source_$sha.tgz") HEAD
} finally { Pop-Location }
$md5 = (Get-FileHash -Algorithm MD5 (Join-Path $test "street12-nx-ultimate.nro")).Hash.ToLower()
Write-Output "package: $out"
Write-Output ("NRO {0:N1} MB, md5 {1}; commit {2}" -f ((Get-Item $nro).Length / 1MB), $md5, $sha)
Get-ChildItem -Recurse $out | Where-Object { -not $_.PSIsContainer } | Select-Object FullName, Length | Format-Table -AutoSize
