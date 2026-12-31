# Packs a Windows build into a zip: the program, the DLLs next to it, the license and a short readme.
# Its symbols (mgs_snakes.pdb, ~280 MB zipped with three releases built in) stay out of the zip and are
# kept in build\release\symbols\<zip name>\: crash logs give module + offset (main.cpp moduleOffset),
# read with them.
#   powershell -ExecutionPolicy Bypass -File tools\make_release_win.ps1 [-BuildDir build\windows] [-Out build\TwinSnakesDecomp-windows-x64.zip]
# The program holds the recompiled game: the zip is for the person whose disc it was built from.
param(
    [string]$BuildDir = "",
    [string]$Out = ""
)
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
if (-not $BuildDir) { $BuildDir = Join-Path $root "build\windows" }
if (-not $Out) { $Out = Join-Path $root "build\TwinSnakesDecomp-windows-x64.zip" }
# Downloads install newer releases themselves (update.cpp) only when built with -DR2_RELEASE=ON
# (powershell -File tools\build.ps1 -BuildDir build\release-win -Configure -CMakeArgs -DR2_RELEASE=ON).
$cache = Join-Path $BuildDir "CMakeCache.txt"
if (-not (Select-String -Path $cache -Pattern '^R2_RELEASE:BOOL=ON' -Quiet)) {
    throw "$BuildDir is not a release build (-DR2_RELEASE=ON): its downloads could not update themselves"
}
$stage = Join-Path $root "build\release-windows\Twin Snakes Decomp"
if (Test-Path (Split-Path $stage)) { Remove-Item -Recurse -Force (Split-Path $stage) }
New-Item -ItemType Directory -Force $stage | Out-Null

Copy-Item (Join-Path $BuildDir "mgs_snakes.exe") $stage
$symbols = Join-Path $root ("build\release\symbols\" + [IO.Path]::GetFileNameWithoutExtension($Out))
New-Item -ItemType Directory -Force $symbols | Out-Null
Copy-Item (Join-Path $BuildDir "mgs_snakes.exe"), (Join-Path $BuildDir "mgs_snakes.pdb") $symbols
Get-ChildItem $BuildDir -Filter *.dll | Copy-Item -Destination $stage
# (HDR when Vulkan is used: the port's Vulkan layer tsr_hdr_layer.dll comes with the DLLs above, its manifest here)
if (Test-Path (Join-Path $BuildDir "tsr_hdr_layer.json")) { Copy-Item (Join-Path $BuildDir "tsr_hdr_layer.json") $stage }

# The Visual C++ runtime the build was made with, next to the program (Microsoft's app-local
# deployment; the loader takes these before System32's). Without it a PC lacking the runtime got
# "MSVCP140.dll was not found", and one with an older runtime (before 14.40, VS 2022 17.10)
# crashed silently at the first std::mutex lock (issue #14: "it doesn't display anything").
$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -property installationPath
$redist = Get-ChildItem (Join-Path $vs "VC\Redist\MSVC") -Directory | Where-Object { $_.Name -match '^14\.' } |
    Sort-Object { [version]$_.Name } | Select-Object -Last 1
$crt = Join-Path $redist.FullName "x64\Microsoft.VC143.CRT"
foreach ($dll in "msvcp140.dll", "msvcp140_atomic_wait.dll", "vcruntime140.dll", "vcruntime140_1.dll") {
    Copy-Item (Join-Path $crt $dll) $stage
}
"Visual C++ runtime {0}" -f $redist.Name

# Portable: settings, the memory card, save states, logs, the shader cache, texture packs and
# codes go into user\ next to mgs_snakes.exe (mods.cpp portableDir), so the folder can live anywhere
New-Item -ItemType Directory -Force (Join-Path $stage "user") | Out-Null
@"
Twin Snakes Decomp keeps everything of yours in this folder: settings.ini, input.json (controls), saves\ (the
memory card), states\ (save states), logs\ (a log per session), textures\ (texture packs, laid
out as in Dolphin's Load\Textures), codes.ini, and the shader cache. Move or copy the whole
Twin Snakes Decomp folder (on another drive, a NAS, a USB stick) and it comes along.

Updating: unzip the new version, then copy this folder over the new one's.
"@ | Set-Content -Encoding utf8 (Join-Path $stage "user\README.txt")
Copy-Item (Join-Path $root "LICENSE") (Join-Path $stage "LICENSE.txt")
# RecompLauncher's profile (setup, settings, saves): next to the program, at the top of the zip's folder
Copy-Item (Join-Path $root "recomplauncher.json") $stage
# The starter shader list (tools\make_shader_seed.py): Aurora merges it into the player's shader
# cache at every start, so a new install compiles those shaders before the game begins.
$seed = Join-Path $root "build\initial_pipeline_cache.db"
if (Test-Path $seed) { Copy-Item $seed $stage }
else { Write-Warning "no build\initial_pipeline_cache.db: the zip has no starter shader list (python tools\make_shader_seed.py)" }
python (Join-Path $root "tools\third_party_notices.py") $BuildDir (Join-Path $stage "THIRD_PARTY_NOTICES.txt")
if ($LASTEXITCODE) { throw "third_party_notices.py failed" }
@"
Twin Snakes Decomp - a PC port of Metal Gear Solid: The Twin Snakes, built on a decompilation of the game

Requirements
  64-bit Windows 10 or 11, a CPU with AVX2 (Intel Haswell / AMD Zen or newer), a graphics card
  with Direct3D 12 or Vulkan. NVIDIA DLSS (the menu's DISPLAY page) needs a GeForce RTX card; its
  nvngx_dlss.dll comes with this program under NVIDIA's license (THIRD_PARTY_NOTICES.txt).

Your own disc images
  Twin Snakes Decomp needs your Twin Snakes discs (USA, GGSEA4, revision 0, discs 1 and 2) as
  .iso, .gcm, .rvz, .wia or .gcz (Dolphin's formats), wherever they are: start mgs_snakes.exe and choose
  them on the launcher's disc page (type or paste a path, the file dialog, or the built-in
  browser). Twin Snakes Decomp remembers them, and disc 2 next to disc 1 is found by itself. The
  game uses both at once: no disc is ever changed. Discs next to mgs_snakes.exe are found by themselves;
  --disc "<path>" overrides disc 1 for one start (--disc2 "<path>" disc 2).

RecompLauncher
  Twin Snakes Decomp can also be set up and started from RecompLauncher: it asks for the two
  discs, shows the settings on the game's page, backs up the memory card and installs new versions
  (recomplauncher.json next to mgs_snakes.exe tells it how). Started from it, everything of yours
  is kept in its recompdata folder instead of user\.

Playing
  F1 or the controller's Back/View button opens the menu: display, controls, cheats,
  RetroAchievements (log in on the ACHIEVEMENTS page), mods, reset and quit (first page).
  Save states: Back + RB / Back + LB (F5 / F8).

Where things are (portable: everything stays in this folder)
  user\ next to mgs_snakes.exe: settings, the memory card (user\saves\GGSEA4_A.raw; Dolphin and
  Nintendont .raw cards of any size work there), save states, session logs, the shader cache,
  texture packs (user\textures\GGSEA4\, laid out as in Dolphin's Load\Textures) and codes.
  The Microsoft Visual C++ runtime DLLs come with it: nothing to install.

Reporting a problem
  On GitHub Issues (github.com/gminustwo/mgs-snakes/issues), with the session log from
  user\logs of the session where it happened.
"@ | Set-Content -Encoding utf8 (Join-Path $stage "README.txt")

New-Item -ItemType Directory -Force (Split-Path -Parent ([IO.Path]::GetFullPath($Out))) | Out-Null
if (Test-Path $Out) { Remove-Item -Force $Out }
Compress-Archive -Path $stage -DestinationPath $Out -CompressionLevel Optimal
"{0}: {1:N0} MB" -f $Out, ((Get-Item $Out).Length / 1MB)
