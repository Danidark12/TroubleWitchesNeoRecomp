#!/usr/bin/env bash
# Makes the Linux release in out/release (run from the repository on Linux):
#
#   TroubleWitchesNeoRecomp-<version>-linux-x64.tar.gz
#     The installer, the project source, the ReXGlue SDK for Linux and the bundled languages and
#     font. Players unpack it, run ./INSTALL.sh and pick their own game files; the game is
#     recompiled on their PC. No game files and no recompiled game code are in it.
#
# The HD texture pack is the same for every system: make it with scripts/make_release.ps1.
#
# Usage: scripts/make_release_linux.sh [--version 1.0.0] [--sdk <ReXGlue SDK for Linux>]
#   The SDK folder is the one with bin/rexglue and lib/ (an installed SDK, linux-amd64).
set -euo pipefail

version=1.0.0
sdk="${REXGLUE_SDK:-$HOME/rexglue-sdk}"
while [ $# -gt 0 ]; do
  case "$1" in
    --version) version="$2"; shift 2 ;;
    --sdk) sdk="$2"; shift 2 ;;
    *) echo "Unknown option: $1"; exit 2 ;;
  esac
done

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out_dir="$root/out/release"
name=TroubleWitchesNeoRecomp
rel="$out_dir/$name-linux"
pkg="$rel/$name"

rex="$(find "$sdk" -path '*/bin/rexglue' -type f 2>/dev/null | head -1)"
[ -n "$rex" ] || { echo "ReXGlue SDK for Linux not found in $sdk (pass --sdk)."; exit 1; }
sdk_dir="$(dirname "$(dirname "$rex")")"
echo "Main package $version (Linux)"
echo "  SDK: $sdk_dir"

rm -rf "$rel"
mkdir -p "$pkg/installer" "$pkg/project" "$pkg/sdk"

# Installer and documents
cp "$root/tools/installer/INSTALL.sh" "$root/tools/installer/INSTALL_STEAMDECK.sh" "$pkg/"
cp "$root/tools/installer/install.sh" "$root/tools/installer/prepare.sh" \
   "$root/tools/installer/stfs_extract.py" "$root/tools/installer/icon.png" "$pkg/installer/"
chmod +x "$pkg/INSTALL.sh" "$pkg/INSTALL_STEAMDECK.sh" "$pkg/installer/install.sh" "$pkg/installer/prepare.sh"
# RecompLauncher: its file at the top, and the release the setup step builds for
cp "$root/recomplauncher.json" "$pkg/"
printf '%s' "$version" > "$pkg/installer/build_version.txt"
cp "$root/README.md" "$root/LICENSE" "$root/THIRD_PARTY_NOTICES.md" \
   "$root/tools/gamecontrollerdb.txt" "$root/tools/gamecontrollerdb.LICENSE" "$pkg/"
cp -r "$root/fonts" "$pkg/fonts"

# Project source, recompiled on the player's PC
cp "$root/CMakeLists.txt" "$root/CMakePresets.json" "$root/twneo_manifest.toml" "$pkg/project/"
cp -r "$root/src" "$root/thirdparty" "$pkg/project/"

# ReXGlue SDK (Linux x64)
cp -a "$sdk_dir" "$pkg/sdk/linux-amd64"

# Bundled languages, already in place (game/mods/<name>): nothing to unpack when installing
for z in "$root"/translations/*.zip; do
  [ -f "$z" ] || continue
  lang="$(basename "$z" .zip)"
  mkdir -p "$pkg/game/mods/$lang"
  python3 -I -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' "$z" "$pkg/game/mods/$lang"
  echo "  Language: $lang"
done

tarball="$out_dir/$name-$version-linux-x64.tar.gz"
rm -f "$tarball"
tar -C "$rel" -czf "$tarball" "$name"
echo "  $tarball  ($(( $(stat -c %s "$tarball") / 1048576 )) MB)"
echo "Done. Upload it to the GitHub release, next to the Windows zip."
