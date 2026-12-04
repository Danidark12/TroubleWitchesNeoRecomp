# Trouble Witches Neo! Recomp - installer.
#
# 1. You select the two files of your own copy of the game, in the Xbox 360 GOD/STFS format:
#    the game (about 990 MB) and, optionally, the "Game Add-on Luca" DLC (60 KB).
# 2. The game is extracted next to this folder, then recompiled on your PC with the ReXGlue SDK
#    (included) and your C++ build tools (installed for you if missing).
# 3. The program is installed here, with shortcuts on the Desktop and in the Start menu.
#
# Nothing of the game is downloaded or uploaded: your files never leave your PC.
#
# Options: -KeepBuild keeps the build files (project\out, project\generated) after a successful
# build; -SkipBuild only extracts the game and DLC (the program must already be here).
#
# -Launcher: the setup step of RecompLauncher (see recomplauncher.json). No window and no
# questions: the game file comes in TWNEO_GAME and the Luca DLC in TWNEO_DLC1 (both optional when
# the game is already extracted here), progress goes out as "progress <0..1> <text>" lines, a
# wrong file as "wrong-input <id> <reason>", and no shortcuts are made. The Build Tools are
# installed only with --accept-vs-license. Without -Launcher nothing changes.
param([switch]$KeepBuild, [switch]$SkipBuild, [switch]$Launcher,
      [Parameter(ValueFromRemainingArguments = $true)][string[]]$Extra)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$log = Join-Path $root 'install_log.txt'
"=== $(Get-Date) ===" | Set-Content -LiteralPath $log -Encoding UTF8
if ($Launcher) { [Console]::OutputEncoding = [Text.Encoding]::UTF8 }
$AcceptVs = $Extra -contains '--accept-vs-license'
function L($s, $c = 'Gray') { Write-Host $s -ForegroundColor $c; Add-Content -LiteralPath $log -Value $s -Encoding UTF8 }
# RecompLauncher progress line (launcher mode only).
function P([double]$f, $s) {
  if ($Launcher) { [Console]::Out.WriteLine('progress ' + $f.ToString('0.00', [Globalization.CultureInfo]::InvariantCulture) + ' ' + $s) }
}
$StepAt = @{ 1 = 0.0; 2 = 0.05; 3 = 0.15; 4 = 0.3; 5 = 0.95; 6 = 0.98 }
function Step($n, $s) { L ''; L ("[$n/6] " + $s) 'Cyan'; P $StepAt[$n] $s }
function Fail($s) {
  L ''
  if ($Launcher) {   # the reason goes last: it's what the player reads
    L ('Details are in ' + $log) 'Red'
    L $s 'Red'
    exit 1
  }
  L ('ERROR: ' + $s) 'Red'
  L ('Details are in ' + $log) 'Red'
  [void][System.Windows.Forms.MessageBox]::Show($s + "`n`nDetails: install_log.txt", 'Trouble Witches Neo! Recomp', 'OK', 'Error')
  exit 1
}
# A file the player picked in RecompLauncher that is not the right one.
function Wrong($id, $s) {
  L ('Wrong file (' + $id + '): ' + $s) 'Red'
  [Console]::Out.WriteLine('wrong-input ' + $id + ' ' + $s)
  exit 1
}
# Runs a program, showing and logging its output; returns the exit code.
function Run($exe, [string[]]$a) {
  L ('> ' + $exe + ' ' + ($a -join ' ')) 'DarkGray'
  $ErrorActionPreference = 'Continue'
  & $exe @a 2>&1 | ForEach-Object { $t = "$_"; Write-Host $t; Add-Content -LiteralPath $log -Value $t -Encoding UTF8 }
  return $LASTEXITCODE
}
function Ask($text) {
  return [System.Windows.Forms.MessageBox]::Show($text, 'Trouble Witches Neo! Recomp', 'YesNo', 'Question') -eq 'Yes'
}
function Refresh-Path {
  $env:PATH = [Environment]::GetEnvironmentVariable('PATH', 'Machine') + ';' + [Environment]::GetEnvironmentVariable('PATH', 'User') + ';' + $env:PATH
}

Add-Type -AssemblyName System.Windows.Forms
$code = @'
using System;
using System.IO;
using System.Collections.Generic;
using System.Security.Cryptography;
using System.Text;

public class StfsExtractor
{
    const int BS = 0x1000;
    FileStream f;
    long baseOff;
    int bpht;
    SHA1 sha = SHA1.Create();
    public int BadBlocks = 0;

    class Entry { public string Name; public bool IsDir; public bool Contig; public int NBlocks; public int Start; public int Parent; public long Size; }

    static int Phys(long b, int bpht)
    {
        long blk = b; long bas = 0xAA;
        for (int i = 0; i < 3; i++)
        {
            blk += ((b + bas) / bas) * bpht;
            if (b < bas) break;
            bas *= 0xAA;
        }
        return (int)blk;
    }

    byte[] ReadPhys(long p)
    {
        byte[] buf = new byte[BS];
        f.Seek(baseOff + p * BS, SeekOrigin.Begin);
        int got = 0;
        while (got < BS) { int n = f.Read(buf, got, BS - got); if (n <= 0) break; got += n; }
        return buf;
    }

    static bool Eq(byte[] a, byte[] b, int bo)
    {
        for (int i = 0; i < 20; i++) if (a[i] != b[bo + i]) return false;
        return true;
    }

    byte[] ReadBlock(int b, out int next)
    {
        byte[] data = ReadPhys(Phys(b, bpht));
        int g0 = (b / 0xAA) * 0xAA;
        int tp = Phys(g0, bpht) - bpht;
        int idx = (b % 0xAA) * 0x18;
        byte[] dig = sha.ComputeHash(data);
        for (int c = 0; c < bpht; c++)
        {
            byte[] t = ReadPhys(tp + c);
            if (Eq(dig, t, idx))
            {
                next = (t[idx + 0x15] << 16) | (t[idx + 0x16] << 8) | t[idx + 0x17];
                return data;
            }
        }
        BadBlocks++;
        byte[] t0 = ReadPhys(tp);
        next = (t0[idx + 0x15] << 16) | (t0[idx + 0x16] << 8) | t0[idx + 0x17];
        return data;
    }

    public static string Run(string package, string outDir)
    {
        StringBuilder log = new StringBuilder();
        StfsExtractor s = new StfsExtractor();
        using (s.f = new FileStream(package, FileMode.Open, FileAccess.Read, FileShare.Read))
        {
            byte[] h = new byte[0x400];
            s.f.Read(h, 0, h.Length);
            string magic = Encoding.ASCII.GetString(h, 0, 4);
            if (magic != "LIVE" && magic != "PIRS" && magic != "CON ") throw new Exception("Not an STFS package: " + magic);
            int headerSize = (h[0x340] << 24) | (h[0x341] << 16) | (h[0x342] << 8) | h[0x343];
            int flags = h[0x37B];
            int ftCount = h[0x37C] | (h[0x37D] << 8);
            int ftBlock = h[0x37E] | (h[0x37F] << 8) | (h[0x380] << 16);
            s.bpht = ((flags & 1) != 0) ? 1 : 2;
            s.baseOff = (headerSize + 0xFFF) & ~0xFFF;

            MemoryStream raw = new MemoryStream();
            int b = ftBlock;
            for (int i = 0; i < ftCount; i++) { int nx; byte[] d = s.ReadBlock(b, out nx); raw.Write(d, 0, d.Length); b = nx; }
            byte[] r = raw.ToArray();
            List<Entry> ents = new List<Entry>();
            for (int i = 0; i + 0x40 <= r.Length; i += 0x40)
            {
                int nl = r[i + 0x28] & 0x3F;
                if (nl == 0) break;
                Entry e = new Entry();
                e.Name = Encoding.ASCII.GetString(r, i, nl);
                e.IsDir = (r[i + 0x28] & 0x80) != 0;
                e.Contig = (r[i + 0x28] & 0x40) != 0;
                e.NBlocks = r[i + 0x29] | (r[i + 0x2A] << 8) | (r[i + 0x2B] << 16);
                e.Start = r[i + 0x2F] | (r[i + 0x30] << 8) | (r[i + 0x31] << 16);
                e.Parent = (short)((r[i + 0x32] << 8) | r[i + 0x33]);
                e.Size = (uint)((r[i + 0x34] << 24) | (r[i + 0x35] << 16) | (r[i + 0x36] << 8) | r[i + 0x37]);
                ents.Add(e);
            }
            int files = 0;
            for (int i = 0; i < ents.Count; i++)
            {
                List<string> parts = new List<string>();
                int k = i;
                while (k >= 0 && k < ents.Count) { parts.Insert(0, ents[k].Name); k = ents[k].Parent; }
                string outPath = Path.Combine(outDir, string.Join(Path.DirectorySeparatorChar.ToString(), parts.ToArray()));
                if (ents[i].IsDir) { Directory.CreateDirectory(outPath); continue; }
                Directory.CreateDirectory(Path.GetDirectoryName(outPath));
                Entry e = ents[i];
                long left = e.Size; int blk = e.Start;
                using (FileStream o = new FileStream(outPath, FileMode.Create, FileAccess.Write))
                {
                    while (left > 0)
                    {
                        int nx; byte[] d = s.ReadBlock(blk, out nx);
                        int n = (int)Math.Min(BS, left);
                        o.Write(d, 0, n);
                        left -= n;
                        blk = e.Contig ? blk + 1 : nx;
                    }
                }
                files++;
                log.AppendLine("  " + string.Join("/", parts.ToArray()) + "  (" + e.Size + " bytes)");
            }
            log.AppendLine("Files extracted: " + files + "   Bad blocks: " + s.BadBlocks);
        }
        return log.ToString();
    }
}
'@
Add-Type -TypeDefinition $code -Language CSharp

$TitleId = '584109B8'
$GameType = 0x000D0000   # Xbox Live Arcade title
$DlcType = 0x00000002    # Marketplace content (add-on)

function Read-StfsInfo($path) {
  $fs = [IO.File]::OpenRead($path)
  try {
    if ($fs.Length -lt 0x971A) { return $null }
    $h = New-Object byte[] 0x1800
    [void]$fs.Read($h, 0, $h.Length)
  } finally { $fs.Close() }
  $magic = [Text.Encoding]::ASCII.GetString($h, 0, 4)
  if ($magic -ne 'LIVE' -and $magic -ne 'PIRS' -and $magic -ne 'CON ') { return $null }
  $type = ([uint32]$h[0x344] -shl 24) -bor ([uint32]$h[0x345] -shl 16) -bor ([uint32]$h[0x346] -shl 8) -bor $h[0x347]
  $title = ('{0:X2}{1:X2}{2:X2}{3:X2}' -f $h[0x360], $h[0x361], $h[0x362], $h[0x363])
  $name = [Text.Encoding]::BigEndianUnicode.GetString($h, 0x411, 0x80).Split([char]0)[0]
  return [pscustomobject]@{ Path = $path; Type = $type; Title = $title; Name = $name; File = [IO.Path]::GetFileName($path) }
}

# DLC content header (XCONTENT_AGGREGATE_DATA + license mask) read by the runtime.
function Write-DlcHeader($dest, $fileName, $displayName) {
  $b = New-Object byte[] 0x14C
  $b[3] = 1; $b[7] = 2                                   # device 1, content type 2 (big-endian)
  $dn = [Text.Encoding]::BigEndianUnicode.GetBytes($displayName)
  [Array]::Copy($dn, 0, $b, 8, [Math]::Min($dn.Length, 254))
  $fn = [Text.Encoding]::ASCII.GetBytes($fileName)
  [Array]::Copy($fn, 0, $b, 264, [Math]::Min($fn.Length, 42))
  $b[0x140] = 0x58; $b[0x141] = 0x41; $b[0x142] = 0x09; $b[0x143] = 0xB8   # title id
  for ($i = 0x148; $i -lt 0x14C; $i++) { $b[$i] = 0xFF }                    # license: full
  [IO.File]::WriteAllBytes($dest, $b)
}

L ''
L 'Trouble Witches Neo! Recomp - installer' 'Cyan'
L 'Your game files never leave this PC. The whole install takes about 15 to 40 minutes.'

# What the last finished build was made from (launcher mode): the release it came with.
$builtStamp = Join-Path $root 'built_version.txt'
$releaseVersion = ''
$rv = Join-Path $PSScriptRoot 'build_version.txt'
if (Test-Path $rv) { $releaseVersion = (Get-Content -LiteralPath $rv -Raw).Trim() }

# ---------------------------------------------------------------------------------------------
Step 1 'Select your game files'
$game = $null; $dlcs = @()
if ($Launcher) {
  if ($env:TWNEO_GAME) {
    $game = Read-StfsInfo $env:TWNEO_GAME
    if (-not $game -or $game.Title -ne $TitleId -or $game.Type -ne $GameType) {
      Wrong 'game' 'This is not Trouble Witches Neo! (title 584109B8). Pick the big file (about 990 MB) from the 584109B8\000D0000 folder.'
    }
  } elseif (-not (Test-Path (Join-Path $root 'game\default.xex'))) {
    Fail 'Pick your copy of Trouble Witches Neo! (the 990 MB file from 584109B8\000D0000) and set up again.'
  }
  if ($env:TWNEO_DLC1) {
    $d = Read-StfsInfo $env:TWNEO_DLC1
    if (-not $d -or $d.Title -ne $TitleId -or $d.Type -ne $DlcType) {
      Wrong 'dlc1' 'This is not the Luca DLC of Trouble Witches Neo!. Pick the 60 KB file from the 584109B8\00000002 folder.'
    }
    $dlcs = @($d)
  }
}
while (-not $Launcher -and -not $game) {
  $dlg = New-Object System.Windows.Forms.OpenFileDialog
  $dlg.Title = 'Select the Trouble Witches Neo! GOD files: the game (about 990 MB) and the Luca DLC (60 KB). Select both with Ctrl.'
  $dlg.Filter = 'Xbox 360 GOD / STFS files|*.*'
  $dlg.Multiselect = $true
  $dlg.CheckFileExists = $true
  if ($dlg.ShowDialog() -ne [System.Windows.Forms.DialogResult]::OK) { L 'Cancelled.' 'Yellow'; exit 1 }
  $found = @($dlg.FileNames | ForEach-Object { Read-StfsInfo $_ } | Where-Object { $_ -and $_.Title -eq $TitleId })
  $game = $found | Where-Object { $_.Type -eq $GameType } | Select-Object -First 1
  $dlcs = @($found | Where-Object { $_.Type -eq $DlcType })
  if (-not $game) {
    $msg = 'None of the selected files is Trouble Witches Neo! (title 584109B8).' + "`n`n" +
           'Select the big file (about 990 MB) inside the 584109B8\000D0000 folder, and the DLC file (60 KB, in 584109B8\00000002) if you have it.'
    if (-not (Ask ($msg + "`n`nTry again?"))) { L 'Cancelled.' 'Yellow'; exit 1 }
  }
}
if ($game) { L ('Game: ' + $game.Name + '  (' + $game.File + ')') 'Green' } elseif ($Launcher) { L 'Game: already extracted here.' 'Green' }
foreach ($d in $dlcs) { L ('DLC:  ' + $d.Name + '  (' + $d.File + ')') 'Green' }
if ($dlcs.Count -eq 0 -and $Launcher) {
  L 'No DLC: Luca will not be available.' 'Yellow'
} elseif ($dlcs.Count -eq 0) {
  if (-not (Ask "The Luca DLC was not selected. Install without it?`n`n(You can run INSTALL.bat again later to add it.)")) { L 'Cancelled.' 'Yellow'; exit 1 }
  L 'No DLC: Luca will not be available.' 'Yellow'
}

# ---------------------------------------------------------------------------------------------
Step 2 'Extracting the game (about 1 GB)'
$gameDir = Join-Path $root 'game'
if ($game) {
  $out = [StfsExtractor]::Run($game.Path, $gameDir)
  Add-Content -LiteralPath $log -Value $out -Encoding UTF8
}
$xex = Join-Path $gameDir 'default.xex'
if (-not (Test-Path $xex)) { Fail 'The game could not be extracted.' }
L 'Game extracted.' 'Green'

$content = Join-Path $root ('user\0000000000000000\' + $TitleId)
foreach ($d in $dlcs) {
  L ('Installing DLC: ' + $d.Name)
  $dir = Join-Path $content ('00000002\' + $d.File)
  $out = [StfsExtractor]::Run($d.Path, $dir)
  Add-Content -LiteralPath $log -Value $out -Encoding UTF8
  $hdrDir = Join-Path $content 'Headers\00000002'
  New-Item -ItemType Directory -Force -Path $hdrDir | Out-Null
  Write-DlcHeader (Join-Path $hdrDir ($d.File + '.header')) $d.File $d.Name
}

$exeDest = Join-Path $root 'twneo.exe'
$alreadyBuilt = $Launcher -and $releaseVersion -and (Test-Path $exeDest) -and (Test-Path $builtStamp) -and
                ((Get-Content -LiteralPath $builtStamp -Raw).Trim() -eq $releaseVersion)
if ($alreadyBuilt) {
  L ('Already built for release ' + $releaseVersion + '.') 'Green'
} elseif ($SkipBuild) {
  if (-not (Test-Path $exeDest)) { Fail 'twneo.exe is not here yet: run INSTALL.bat without -SkipBuild.' }
} else {
  # -------------------------------------------------------------------------------------------
  Step 3 'Checking the build tools'
  $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
  function Find-VS {
    if (-not (Test-Path $vswhere)) { return $null }
    return (& $vswhere -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
  }
  function Winget-Install($ids, [string[]]$extra) {
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { return $false }
    foreach ($id in $ids) {
      $c = Run 'winget' (@('install', '--id', $id, '-e', '--accept-package-agreements', '--accept-source-agreements') + $extra)
      if ($c -eq 0) { Refresh-Path; return $true }
    }
    return $false
  }
  $vs = Find-VS
  if (-not $vs) {
    $msg = 'The game is recompiled on your PC, which needs the free Microsoft C++ Build Tools (Visual Studio Build Tools, about 6 GB).' +
           "`n`nInstall them now? Windows may ask for permission."
    if ($Launcher -and -not $AcceptVs) { Fail 'This PC needs the Microsoft C++ Build Tools to build the game. Tick "Microsoft Visual Studio Build Tools" on the setup screen and set up again.' }
    if (-not $Launcher -and -not (Ask $msg)) { Fail 'The C++ Build Tools are needed. Install "Visual Studio Build Tools" with "Desktop development with C++" and the "C++ Clang Compiler for Windows", then run INSTALL.bat again.' }
    L 'Installing the Visual Studio Build Tools (this can take 10 to 30 minutes)...'
    $override = '--wait --passive --norestart --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 ' +
                '--add Microsoft.VisualStudio.Component.VC.Llvm.Clang --add Microsoft.VisualStudio.Component.VC.CMake.Project --includeRecommended'
    [void](Winget-Install @('Microsoft.VisualStudio.BuildTools', 'Microsoft.VisualStudio.2026.BuildTools', 'Microsoft.VisualStudio.2022.BuildTools') @('--override', $override))
    $vs = Find-VS
    if (-not $vs) {
      Start-Process 'https://visualstudio.microsoft.com/downloads/'
      Fail 'Could not install the Build Tools automatically. Install "Build Tools for Visual Studio" (page opened) with "Desktop development with C++" and the "C++ Clang Compiler for Windows", then run INSTALL.bat again.'
    }
  }
  L ('Visual Studio: ' + $vs) 'Green'
  & (Join-Path $vs 'Common7\Tools\Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null

  # Clang 20 or newer: the standalone LLVM if installed, else the one in Visual Studio.
  function Clang-Major($exe) {
    try { $v = & $exe --version 2>$null | Select-Object -First 1; if ($v -match 'version (\d+)') { return [int]$Matches[1] } } catch {}
    return 0
  }
  $clangDirs = @('C:\Program Files\LLVM\bin', (Join-Path $vs 'VC\Tools\Llvm\x64\bin'))
  $clangDir = $clangDirs | Where-Object { (Test-Path (Join-Path $_ 'clang.exe')) -and (Clang-Major (Join-Path $_ 'clang.exe')) -ge 20 } | Select-Object -First 1
  if (-not $clangDir) {
    L 'Installing LLVM/Clang...'
    [void](Winget-Install @('LLVM.LLVM') @('--silent'))
    if ((Clang-Major 'C:\Program Files\LLVM\bin\clang.exe') -ge 20) { $clangDir = 'C:\Program Files\LLVM\bin' }
    else { Fail 'Clang 20 or newer is needed. Install LLVM from https://github.com/llvm/llvm-project/releases and run INSTALL.bat again.' }
  }
  $env:PATH = $clangDir + ';' + $env:PATH
  L ('Clang: ' + $clangDir + ' (version ' + (Clang-Major (Join-Path $clangDir 'clang.exe')) + ')') 'Green'

  if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { L 'Installing CMake...'; [void](Winget-Install @('Kitware.CMake') @('--silent')) }
  if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) { L 'Installing Ninja...'; [void](Winget-Install @('Ninja-build.Ninja') @()) }
  if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { Fail 'CMake was not found. Install it from https://cmake.org/download/ and run INSTALL.bat again.' }
  if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) { Fail 'Ninja was not found. Install it (winget install Ninja-build.Ninja) and run INSTALL.bat again.' }

  $sdk = Join-Path $root 'sdk\win-amd64'
  if (-not (Test-Path (Join-Path $sdk 'bin\rexglue.exe'))) { Fail 'The ReXGlue SDK (sdk\win-amd64) is missing from this folder. Download the release zip again.' }
  $env:PATH = (Join-Path $sdk 'bin') + ';' + $env:PATH
  $env:CMAKE_PREFIX_PATH = $sdk

  # -------------------------------------------------------------------------------------------
  Step 4 'Recompiling the game (10 to 30 minutes, depending on your PC)'
  $proj = Join-Path $root 'project'
  Remove-Item -LiteralPath $builtStamp -Force -ErrorAction SilentlyContinue
  New-Item -ItemType Directory -Force -Path (Join-Path $proj 'assets') | Out-Null
  Copy-Item -LiteralPath $xex -Destination (Join-Path $proj 'assets\default.xex') -Force
  Push-Location $proj
  $c = Run 'cmake' @('--preset', 'win-amd64')
  if ($c -ne 0) { Pop-Location; Fail 'The build could not be configured (cmake).' }
  $c = Run 'cmake' @('--build', '--preset', 'win-amd64-release')
  Pop-Location
  if ($c -ne 0) { Fail 'The recompilation failed.' }
  $bin = Join-Path $proj 'out\build\win-amd64\Release'
  if (-not (Test-Path (Join-Path $bin 'twneo.exe'))) { Fail 'twneo.exe was not built.' }

  # -------------------------------------------------------------------------------------------
  Step 5 'Installing the program'
  Copy-Item (Join-Path $bin '*.exe'), (Join-Path $bin '*.dll') $root -Force
  if ($releaseVersion) { [IO.File]::WriteAllText($builtStamp, $releaseVersion) }
  Remove-Item -LiteralPath (Join-Path $proj 'assets\default.xex') -Force -ErrorAction SilentlyContinue
  if (-not $KeepBuild) {
    L 'Removing the build files...'
    foreach ($d in @('out', 'generated')) { Remove-Item -LiteralPath (Join-Path $proj $d) -Recurse -Force -ErrorAction SilentlyContinue }
  }
}

# ---------------------------------------------------------------------------------------------
Step 6 'Settings and shortcuts'
$cfg = Join-Path $root 'twneo.toml'
if (-not (Test-Path $cfg)) {
  $t = "[kernel]`r`nlicense_mask = 1`r`n`r`n[title]`r`ngame_root = 'game'`r`n`r`n[ui]`r`ntitle = 'Trouble Witches Neo!'`r`n"
  [IO.File]::WriteAllText($cfg, $t)
}
if ($Launcher) {   # RecompLauncher starts the game itself: no shortcuts outside this folder
  L 'Done.' 'Green'
  if ($alreadyBuilt) { P 1 'Already built' } else { P 1 'Ready to play' }
  exit 0
}
$sh = New-Object -ComObject WScript.Shell
foreach ($p in @([Environment]::GetFolderPath('Desktop'), [Environment]::GetFolderPath('Programs'))) {
  $lnk = $sh.CreateShortcut((Join-Path $p 'Trouble Witches Neo!.lnk'))
  $lnk.TargetPath = $exeDest; $lnk.WorkingDirectory = $root; $lnk.IconLocation = "$exeDest,0"
  $lnk.Description = 'Trouble Witches Neo! Recomp'
  $lnk.Save()
}

L ''
L 'Done! Start the game from the "Trouble Witches Neo!" shortcut (Desktop or Start menu).' 'Green'
[void][System.Windows.Forms.MessageBox]::Show('Done! Start the game from the "Trouble Witches Neo!" shortcut on your Desktop or Start menu.', 'Trouble Witches Neo! Recomp', 'OK', 'Information')
