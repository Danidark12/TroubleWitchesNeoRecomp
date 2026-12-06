#!/usr/bin/env bash
# Trouble Witches Neo! Recomp - installer for Linux (x86-64).
#
# 1. You pick your own copy of the game: the Xbox 360 GOD/STFS files (game + optional Luca DLC),
#    or a folder with the game already extracted (the one with default.xex).
# 2. The game is extracted next to this folder, then recompiled on your PC with the ReXGlue SDK
#    (needs clang 20 or newer, cmake, ninja and python3).
# 3. A menu entry is made. Your game files never leave your PC.
#
# Usage: ./INSTALL.sh [--game <file or folder>] [--dlc <file>] [--keep-build] [--skip-build]
#   --launcher   RecompLauncher's setup step (see recomplauncher.json): no questions, the game
#                and DLC come in TWNEO_GAME / TWNEO_DLC1, progress goes out as "progress" lines,
#                a wrong file as "wrong-input <id> <reason>", no menu entry is made.
set -u

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/.." && pwd)"
mkdir -p "$root/logs"
log="$root/logs/install_log.txt"   # in logs/ so RecompLauncher reports include it
: > "$log"

TITLE_ID=584109B8
GAME_TYPE=000D0000   # Xbox Live Arcade title
DLC_TYPE=00000002    # Marketplace content (add-on)

game="" ; dlc="" ; launcher=0 ; keep_build=0 ; skip_build=0
while [ $# -gt 0 ]; do
  case "$1" in
    --game) game="${2:-}"; shift 2 ;;
    --game=*) game="${1#--game=}"; shift ;;
    --dlc) dlc="${2:-}"; shift 2 ;;
    --dlc=*) dlc="${1#--dlc=}"; shift ;;
    --launcher) launcher=1; shift ;;
    --keep-build) keep_build=1; shift ;;
    --skip-build) skip_build=1; shift ;;
    --accept-vs-license) shift ;;   # Windows only
    *) echo "Unknown option: $1"; exit 2 ;;
  esac
done
if [ $launcher = 1 ]; then game="${TWNEO_GAME:-$game}"; dlc="${TWNEO_DLC1:-$dlc}"; fi

if [ -t 1 ] && [ $launcher = 0 ]; then C_CYAN=$'\e[36m'; C_GREEN=$'\e[32m'; C_YELLOW=$'\e[33m'; C_RED=$'\e[31m'; C_OFF=$'\e[0m'
else C_CYAN=''; C_GREEN=''; C_YELLOW=''; C_RED=''; C_OFF=''; fi
L() { printf '%s%s%s\n' "${2:-}" "$1" "$C_OFF"; printf '%s\n' "$1" >> "$log"; }
P() { [ $launcher = 1 ] && printf 'progress %s %s\n' "$1" "$2"; return 0; }
step_at=(0 0.00 0.05 0.15 0.30 0.95 0.98)
Step() { L ''; L "[$1/6] $2" "$C_CYAN"; P "${step_at[$1]}" "$2"; }
Fail() {
  L ''
  if [ $launcher = 1 ]; then L "Details are in $log"; L "$1"; exit 1; fi   # the reason goes last
  L "ERROR: $1" "$C_RED"; L "Details are in $log" "$C_RED"; exit 1
}
Wrong() { L "Wrong file ($1): $2" "$C_RED"; printf 'wrong-input %s %s\n' "$1" "$2"; exit 1; }
Ask() {  # yes/no question in the terminal (never in launcher mode)
  [ $launcher = 1 ] && return 1
  local a; read -r -p "$1 [y/N] " a || return 1
  case "$a" in y|Y|yes|s|S|sim) return 0 ;; *) return 1 ;; esac
}
Run() { L "> $*"; "$@" >> "$log" 2>&1; }

L ''
L 'Trouble Witches Neo! Recomp - installer' "$C_CYAN"
L 'Your game files never leave this PC. The whole install takes about 15 to 40 minutes.'

command -v python3 >/dev/null 2>&1 || Fail 'python3 is needed. Install it with your package manager (for example: sudo apt install python3) and run INSTALL.sh again.'
stfs() { python3 -I "$here/stfs_extract.py" "$@"; }
info() { stfs info "$1" 2>/dev/null; }   # "<title id> <content type> <name>"

built_stamp="$root/built_version.txt"
release_version=""
[ -f "$here/build_version.txt" ] && release_version="$(tr -d '\r\n' < "$here/build_version.txt")"

# ---------------------------------------------------------------------------------------------
Step 1 'Select your game files'
pick_files() {  # file dialog if there is one, else a path typed (or dropped) in the terminal
  if command -v zenity >/dev/null 2>&1 && [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    zenity --file-selection --multiple --separator=$'\n' \
      --title='Select the Trouble Witches Neo! GOD files: the game (about 990 MB) and the Luca DLC (60 KB)' 2>/dev/null
  elif command -v kdialog >/dev/null 2>&1 && [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ]; then
    kdialog --getopenfilename "$HOME" --multiple --separate-output \
      --title 'Select the Trouble Witches Neo! GOD files: the game (about 990 MB) and the Luca DLC (60 KB)' 2>/dev/null
  else
    local p
    echo 'Type (or drag here) the path of the game file (about 990 MB, in 584109B8/000D0000),' >&2
    read -r -p 'or of a folder with the extracted game: ' p >&2 || return 1
    p="${p%\'}"; p="${p#\'}"; p="${p%\"}"; p="${p#\"}"; echo "$p"
    read -r -p 'Path of the Luca DLC file (60 KB, in 584109B8/00000002), or Enter for none: ' p >&2 || return 0
    p="${p%\'}"; p="${p#\'}"; p="${p%\"}"; p="${p#\"}"; [ -n "$p" ] && echo "$p"
  fi
}
game_dir=""   # an already extracted game
check_game() {  # sets game / game_dir from a path, or returns 1
  local p="$1" i
  if [ -d "$p" ]; then
    if [ -f "$p/default.xex" ] && [ -d "$p/Data" ]; then game_dir="$(cd "$p" && pwd)"; game=""; return 0; fi
    return 1
  fi
  [ -f "$p" ] || return 1
  i="$(info "$p")"
  [ "${i%% *}" = "$TITLE_ID" ] && [ "$(echo "$i" | cut -d' ' -f2)" = "$GAME_TYPE" ] && { game="$p"; return 0; }
  return 1
}
check_dlc() {
  local i; i="$(info "$1")"
  [ "${i%% *}" = "$TITLE_ID" ] && [ "$(echo "$i" | cut -d' ' -f2)" = "$DLC_TYPE" ]
}

if [ $launcher = 1 ]; then
  if [ -n "$game" ]; then
    check_game "$game" || Wrong game "This is not Trouble Witches Neo! (title 584109B8). Pick the big file (about 990 MB) from the 584109B8/000D0000 folder."
  elif [ ! -f "$root/game/default.xex" ]; then
    Fail 'Pick your copy of Trouble Witches Neo! (the 990 MB file from 584109B8/000D0000) and set up again.'
  fi
  if [ -n "$dlc" ]; then
    check_dlc "$dlc" || Wrong dlc1 "This is not the Luca DLC of Trouble Witches Neo!. Pick the 60 KB file from the 584109B8/00000002 folder."
  fi
else
  given_game="$game"; game=""
  if [ -n "$given_game" ]; then
    check_game "$given_game" || Fail "$given_game is not Trouble Witches Neo! (title 584109B8): give the big file (about 990 MB) from 584109B8/000D0000, or the folder with default.xex."
  fi
  if [ -n "$dlc" ] && ! check_dlc "$dlc"; then Fail "$dlc is not the Luca DLC (the 60 KB file from 584109B8/00000002)."; fi
  while [ -z "$game" ] && [ -z "$game_dir" ]; do
    mapfile -t picked < <(pick_files)
    [ ${#picked[@]} -eq 0 ] && { L 'Cancelled.' "$C_YELLOW"; exit 1; }
    for p in "${picked[@]}"; do
      [ -z "$p" ] && continue
      if check_game "$p"; then :; elif [ -f "$p" ] && check_dlc "$p"; then dlc="$p"; fi
    done
    if [ -z "$game" ] && [ -z "$game_dir" ]; then
      L 'None of the selected files is Trouble Witches Neo! (title 584109B8).' "$C_YELLOW"
      L 'Select the big file (about 990 MB) inside 584109B8/000D0000, and the DLC (60 KB, in 584109B8/00000002) if you have it.' "$C_YELLOW"
      Ask 'Try again?' || { L 'Cancelled.' "$C_YELLOW"; exit 1; }
    fi
  done
fi
if [ -n "$game" ]; then L "Game: $(info "$game" | cut -d' ' -f3-)  ($(basename "$game"))" "$C_GREEN"
elif [ -n "$game_dir" ]; then L "Game: extracted, in $game_dir" "$C_GREEN"
else L 'Game: already extracted here.' "$C_GREEN"; fi
if [ -n "$dlc" ]; then L "DLC:  $(info "$dlc" | cut -d' ' -f3-)  ($(basename "$dlc"))" "$C_GREEN"
else L 'No DLC: Luca will not be available. (Run INSTALL.sh again with it later to add her.)' "$C_YELLOW"; fi

# ---------------------------------------------------------------------------------------------
Step 2 'Extracting the game (about 1 GB)'
game_out="$root/game"
mkdir -p "$game_out"
if [ -n "$game" ]; then
  stfs extract "$game" "$game_out" >> "$log" 2>&1 || Fail 'The game could not be extracted.'
elif [ -n "$game_dir" ] && [ "$game_dir" != "$game_out" ]; then
  cp -a "$game_dir/." "$game_out/" || Fail 'The game folder could not be copied.'
fi
[ -f "$game_out/default.xex" ] || Fail 'The game could not be extracted.'
L 'Game extracted.' "$C_GREEN"

if [ -n "$dlc" ]; then
  L "Installing DLC: $(info "$dlc" | cut -d' ' -f3-)"
  content="$root/user/0000000000000000/$TITLE_ID"
  dlc_file="$(basename "$dlc")"
  stfs extract "$dlc" "$content/00000002/$dlc_file" >> "$log" 2>&1 || Fail 'The DLC could not be extracted.'
  mkdir -p "$content/Headers/00000002"
  # DLC content header (XCONTENT_AGGREGATE_DATA + license mask) read by the runtime
  python3 -I - "$content/Headers/00000002/$dlc_file.header" "$dlc_file" "$(info "$dlc" | cut -d' ' -f3-)" <<'PY'
import sys
dest, file_name, display = sys.argv[1], sys.argv[2], sys.argv[3]
b = bytearray(0x14C)
b[3] = 1; b[7] = 2                                    # device 1, content type 2 (big-endian)
dn = display.encode('utf-16-be')[:254]; b[8:8 + len(dn)] = dn
fn = file_name.encode('ascii', 'replace')[:42]; b[264:264 + len(fn)] = fn
b[0x140:0x144] = bytes.fromhex('584109B8')            # title id
b[0x148:0x14C] = b'\xff\xff\xff\xff'                  # license: full
open(dest, 'wb').write(b)
PY
fi

exe="$root/twneo"
already_built=0
if [ $launcher = 1 ] && [ -n "$release_version" ] && [ -x "$exe" ] && [ -f "$built_stamp" ] && \
   [ "$(tr -d '\r\n' < "$built_stamp")" = "$release_version" ]; then already_built=1; fi

if [ $already_built = 1 ]; then
  L "Already built for release $release_version." "$C_GREEN"
elif [ $skip_build = 1 ]; then
  [ -x "$exe" ] || Fail 'twneo is not here yet: run INSTALL.sh without --skip-build.'
else
  # -------------------------------------------------------------------------------------------
  Step 3 'Checking the build tools'
  cc=""; cxx=""
  clang_major() { "$1" --version 2>/dev/null | sed -n 's/.*clang version \([0-9][0-9]*\).*/\1/p' | head -1; }
  for v in 25 24 23 22 21 20 ""; do
    c="clang${v:+-$v}"; x="clang++${v:+-$v}"
    if command -v "$c" >/dev/null 2>&1 && command -v "$x" >/dev/null 2>&1; then
      m="$(clang_major "$c")"
      if [ -n "$m" ] && [ "$m" -ge 20 ]; then cc="$(command -v "$c")"; cxx="$(command -v "$x")"; break; fi
    fi
  done
  missing=""
  [ -z "$cc" ] && missing="$missing clang(20+)"
  command -v cmake >/dev/null 2>&1 || missing="$missing cmake"
  command -v ninja >/dev/null 2>&1 || missing="$missing ninja"
  if [ -n "$missing" ]; then
    hint=''
    if command -v apt-get >/dev/null 2>&1; then hint='sudo apt install clang-20 cmake ninja-build'
    elif command -v dnf >/dev/null 2>&1; then hint='sudo dnf install clang cmake ninja-build'
    elif command -v pacman >/dev/null 2>&1; then hint='sudo pacman -S --needed clang cmake ninja'
    elif command -v zypper >/dev/null 2>&1; then hint='sudo zypper install clang cmake ninja'
    fi
    Fail "These build tools are missing:$missing. Install them${hint:+ (for example: $hint)} and run INSTALL.sh again. On a Steam Deck, use a Distrobox container."
  fi
  L "Clang: $cxx (version $(clang_major "$cc"))" "$C_GREEN"
  L "CMake: $(cmake --version | head -1)" "$C_GREEN"

  sdk="$root/sdk/linux-amd64"
  [ -x "$sdk/bin/rexglue" ] || Fail 'The ReXGlue SDK (sdk/linux-amd64) is missing from this folder. Download the release zip again.'
  export PATH="$sdk/bin:$PATH"
  export CMAKE_PREFIX_PATH="$sdk"

  # The SDK was built against one release of the GNU C++ library (libstdc++ 13); the game must be
  # built against the same one. Clang uses the newest GCC it finds, which on Fedora, Arch, Bazzite
  # or Homebrew is newer. Then point clang at a GCC of the right release (--gcc-install-dir), from
  # the system or from Homebrew (gcc@13). Running the game later works with any newer libstdc++.
  need_rel="$(sed -n 's/^set(REXGLUE_LIBSTDCXX_RELEASE "\([0-9]*\)").*/\1/p' "$sdk/lib/cmake/rexglue/rexglueConfig.cmake" 2>/dev/null | head -1)"
  stdlib_rel() {  # libstdc++ release clang uses, with the extra flags given
    printf '#include <version>\n_GLIBCXX_RELEASE\n' | "$cxx" "$@" -E -P -x c++ - 2>/dev/null | tr -d ' ' | tail -1
  }
  gcc_flags=""
  if [ -n "$need_rel" ] && [ "$(stdlib_rel)" != "$need_rel" ]; then
    L "Clang uses libstdc++ $(stdlib_rel); the SDK needs libstdc++ $need_rel. Looking for GCC $need_rel..."
    roots=(/usr/lib/gcc /usr/lib64/gcc /usr/local/lib/gcc /opt/gcc*)
    for b in "${HOMEBREW_PREFIX:-}" /home/linuxbrew/.linuxbrew "$HOME/.linuxbrew"; do
      [ -n "$b" ] && roots+=("$b/opt/gcc@$need_rel/lib/gcc" "$b"/Cellar/gcc@"$need_rel"/*/lib/gcc)
    done
    while IFS= read -r d; do
      if [ "$(stdlib_rel --gcc-install-dir="$d")" = "$need_rel" ]; then gcc_flags="--gcc-install-dir=$d"; break; fi
    done < <(for r in "${roots[@]}"; do [ -d "$r" ] && find "$r" -maxdepth 5 -name crtbegin.o -path "*/$need_rel*" 2>/dev/null; done | xargs -r -n1 dirname | sort -u)
    if [ -z "$gcc_flags" ]; then
      hint='Install GCC '"$need_rel"' next to your newer one'
      if command -v brew >/dev/null 2>&1; then hint="$hint: brew install gcc@$need_rel"
      elif command -v apt-get >/dev/null 2>&1; then hint="$hint: sudo apt install g++-$need_rel"
      elif command -v pacman >/dev/null 2>&1; then hint="$hint (on Arch: the gcc$need_rel package from the AUR)"
      fi
      Fail "The ReXGlue SDK needs the GNU C++ library $need_rel (libstdc++ $need_rel), and this PC's compiler uses a newer one. $hint, then set up again. Or run INSTALL_STEAMDECK.sh, which builds in a container and works on any distribution with Distrobox (Bazzite, SteamOS, Fedora Atomic)."
    fi
    L "Using GCC $need_rel from ${gcc_flags#--gcc-install-dir=}" "$C_GREEN"
  fi

  # -------------------------------------------------------------------------------------------
  Step 4 'Recompiling the game (10 to 30 minutes, depending on your PC)'
  proj="$root/project"
  rm -f "$built_stamp"
  mkdir -p "$proj/assets"
  cp -f "$game_out/default.xex" "$proj/assets/default.xex"
  ( cd "$proj" &&
    Run cmake --preset linux-amd64 -DCMAKE_C_COMPILER="$cc" -DCMAKE_CXX_COMPILER="$cxx" \
      ${gcc_flags:+-DCMAKE_C_FLAGS="$gcc_flags" -DCMAKE_CXX_FLAGS="$gcc_flags"} &&
    Run cmake --build --preset linux-amd64-release ) || Fail 'The recompilation failed.'
  bin="$proj/out/build/linux-amd64/Release"
  [ -x "$bin/twneo" ] || Fail 'twneo was not built.'

  # -------------------------------------------------------------------------------------------
  Step 5 'Installing the program'
  cp -f "$bin/twneo" "$root/" && cp -fP "$bin"/*.so* "$root/" || Fail 'The program could not be copied.'
  [ -n "$release_version" ] && printf '%s' "$release_version" > "$built_stamp"
  rm -f "$proj/assets/default.xex"
  if [ $keep_build = 0 ]; then
    L 'Removing the build files...'
    rm -rf "$proj/out" "$proj/generated"
  fi
fi

# ---------------------------------------------------------------------------------------------
Step 6 'Settings and menu entry'
cfg="$root/twneo.toml"
[ -f "$cfg" ] || printf "[kernel]\nlicense_mask = 1\n\n[title]\ngame_root = 'game'\n\n[ui]\ntitle = 'Trouble Witches Neo!'\n" > "$cfg"
if [ $launcher = 1 ]; then   # RecompLauncher starts the game itself: nothing outside this folder
  L 'Done.' "$C_GREEN"
  if [ $already_built = 1 ]; then P 1 'Already built'; else P 1 'Ready to play'; fi
  exit 0
fi
apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
mkdir -p "$apps"
icon="$here/icon.png"
cat > "$apps/trouble-witches-neo-recomp.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Trouble Witches Neo!
Comment=Trouble Witches Neo! Recomp
Exec="$exe"
Path=$root
Icon=$icon
Terminal=false
Categories=Game;
EOF
L ''
L 'Done! Start the game from "Trouble Witches Neo!" in your applications menu, or run ./twneo in this folder.' "$C_GREEN"
