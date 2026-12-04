# Makes the release zips in out\release (run from the repository on Windows):
#
#   TroubleWitchesNeoRecomp-<version>-windows-x64.zip
#     The installer, the project source, the ReXGlue SDK and the bundled languages and font.
#     Players unzip it, run INSTALL.bat and pick their own game files; the game is recompiled
#     on their PC. No game files and no recompiled game code are in it.
#
#   TroubleWitchesNeoRecomp-<version>-HD-Textures-EXPERIMENTAL.zip
#     Only the upscaled textures the HD texture pack really uses (character art and
#     backgrounds, see tools\hd_textures_list.txt), from -Textures <folder>.
#
# Usage: scripts\make_release.ps1 [-Version 1.0.0] [-Sdk <ReXGlue SDK folder>] [-Textures <folder>]
param(
  [string]$Version = '1.0.0',
  [string]$Sdk = (Join-Path $env:USERPROFILE 'rexglue-sdk'),
  [string]$Textures = (Join-Path $env:USERPROFILE 'Jogos\Trouble Witches Neo\game\mods\HD Textures')
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$outDir = Join-Path $root 'out\release'
$name = 'TroubleWitchesNeoRecomp'
function L($s, $c = 'Gray') { Write-Host $s -ForegroundColor $c }
function Copy-Tree($from, $to) {
  New-Item -ItemType Directory -Force -Path $to | Out-Null
  robocopy $from $to /E /NFL /NDL /NJH /NJS /NP | Out-Null
  if ($LASTEXITCODE -ge 8) { throw "copy failed: $from" }
}
function New-Zip($dir, $zip) {
  if (Test-Path $zip) { Remove-Item -LiteralPath $zip -Force }
  [IO.Compression.ZipFile]::CreateFromDirectory($dir, $zip, [IO.Compression.CompressionLevel]::Optimal, $true)
  L ('  ' + $zip + '  (' + [Math]::Round((Get-Item $zip).Length / 1MB) + ' MB)') 'Green'
}

# ---------------------------------------------------------------------------------------------
L "Main package $Version" 'Cyan'
$rel = Join-Path $outDir $name
if (Test-Path $rel) { Remove-Item -LiteralPath $rel -Recurse -Force }
New-Item -ItemType Directory -Force -Path $rel | Out-Null

# Installer and documents
Copy-Item (Join-Path $root 'tools\installer\INSTALL.bat') $rel
New-Item -ItemType Directory -Force -Path (Join-Path $rel 'installer') | Out-Null
Copy-Item (Join-Path $root 'tools\installer\install.ps1') (Join-Path $rel 'installer')
Copy-Item (Join-Path $root 'tools\installer\prepare.bat') (Join-Path $rel 'installer')
# RecompLauncher: its file at the top of the zip, and the release the setup step builds for.
Copy-Item (Join-Path $root 'recomplauncher.json') $rel
[IO.File]::WriteAllText((Join-Path $rel 'installer\build_version.txt'), $Version)
Copy-Item (Join-Path $root 'README.md'), (Join-Path $root 'LICENSE'), (Join-Path $root 'THIRD_PARTY_NOTICES.md') $rel
Copy-Item (Join-Path $root 'tools\gamecontrollerdb.txt'), (Join-Path $root 'tools\gamecontrollerdb.LICENSE') $rel
Copy-Tree (Join-Path $root 'fonts') (Join-Path $rel 'fonts')

# Project source, recompiled on the player's PC
$proj = Join-Path $rel 'project'
New-Item -ItemType Directory -Force -Path $proj | Out-Null
foreach ($f in @('CMakeLists.txt', 'CMakePresets.json', 'twneo_manifest.toml')) { Copy-Item (Join-Path $root $f) $proj }
Copy-Tree (Join-Path $root 'src') (Join-Path $proj 'src')
Copy-Tree (Join-Path $root 'thirdparty') (Join-Path $proj 'thirdparty')

# ReXGlue SDK (Windows x64): the folder that has bin\rexglue.exe
$rex = Get-ChildItem -LiteralPath $Sdk -Recurse -Filter 'rexglue.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $rex) { throw "ReXGlue SDK not found in $Sdk (pass -Sdk)." }
$sdkDir = Split-Path -Parent $rex.DirectoryName
L ('  SDK: ' + $sdkDir)
Copy-Tree $sdkDir (Join-Path $rel 'sdk\win-amd64')

# Bundled languages, already in place (game\mods\<name>): nothing to unpack when installing
Get-ChildItem (Join-Path $root 'translations') -Filter *.zip | ForEach-Object {
  $to = Join-Path $rel ('game\mods\' + $_.BaseName)
  New-Item -ItemType Directory -Force -Path $to | Out-Null
  [IO.Compression.ZipFile]::ExtractToDirectory($_.FullName, $to)
  L ('  Language: ' + $_.BaseName)
}

New-Zip $rel (Join-Path $outDir "$name-$Version-windows-x64.zip")

# ---------------------------------------------------------------------------------------------
if (-not (Test-Path $Textures)) { L "HD textures: folder not found ($Textures), skipped." 'Yellow'; exit 0 }
L 'HD textures (experimental)' 'Cyan'
# Every game texture name -> 1 if the HD pack uses it
$flag = @{}
Get-Content (Join-Path $root 'tools\hd_textures_list.txt') | Where-Object { $_ -and -not $_.StartsWith('#') } | ForEach-Object {
  $p = $_.Split("`t"); $flag[$p[0].ToUpperInvariant()] = ($p[1] -eq '1')
}
# A file belongs to the longest texture name it starts with, followed by a non-letter/digit
# (upscalers add suffixes such as "-low resolution v2-2x").
function Owner($stem) {
  $s = $stem.ToUpperInvariant()
  if ($flag.ContainsKey($s)) { return $s }
  for ($i = $s.Length - 1; $i -gt 0; $i--) {
    if (-not [char]::IsLetterOrDigit($s[$i]) -and $flag.ContainsKey($s.Substring(0, $i))) { return $s.Substring(0, $i) }
  }
  return $null
}
$texRoot = Join-Path $outDir "$name-HD-Textures"
if (Test-Path $texRoot) { Remove-Item -LiteralPath $texRoot -Recurse -Force }
$pack = Join-Path $texRoot 'game\mods\HD Textures (experimental)'
New-Item -ItemType Directory -Force -Path $pack | Out-Null
$kept = 0; $skipped = 0
Get-ChildItem -LiteralPath $Textures -Recurse -File | Where-Object { $_.Extension -match '^\.(png|jpe?g|tga|bmp)$' } | ForEach-Object {
  $o = Owner $_.BaseName
  if ($o -and $flag[$o]) { Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $pack $_.Name) -Force; $kept++ } else { $skipped++ }
}
L ("  $kept textures kept, $skipped not used by the pack")
@"
Trouble Witches Neo! Recomp - HD textures (EXPERIMENTAL)

Upscaled character art and backgrounds. Unzip into the game folder (the one with twneo.exe), so
this folder ends up in game\mods. Then, in the launcher (or the options menu, F1 or L3 + R3),
set "HD textures" to "HD Textures (experimental)" and press PLAY (in-game: restart the game).
Original Mode keeps its original in-game sprites on purpose; only its drawn art is HD.

The game has only 480 MB of memory, as on the Xbox 360. The game uses an HD texture only while
there is room for it and keeps the original otherwise, but HD textures are still in testing and
MAY CRASH THE GAME. If that happens, set "HD textures" back to "Off".
"@ | Set-Content -LiteralPath (Join-Path $pack 'README.txt') -Encoding UTF8
$tz = Join-Path $outDir "$name-$Version-HD-Textures-EXPERIMENTAL.zip"
if (Test-Path $tz) { Remove-Item -LiteralPath $tz -Force }
[IO.Compression.ZipFile]::CreateFromDirectory($texRoot, $tz, [IO.Compression.CompressionLevel]::Fastest, $false)
L ('  ' + $tz + '  (' + [Math]::Round((Get-Item $tz).Length / 1MB) + ' MB)') 'Green'
L 'Done. Upload both zips to a new GitHub release.' 'Green'
