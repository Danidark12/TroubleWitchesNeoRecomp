#!/usr/bin/env bash
# Trouble Witches Neo! Recomp - Steam Deck (SteamOS) installer.
#
# SteamOS has a read-only system without build tools, so this script:
#   1. creates a small Ubuntu 24.04 container with Distrobox (included in SteamOS 3.5 and newer),
#   2. installs the build tools in it (clang 20, cmake, ninja, python3) - nothing changes in SteamOS,
#   3. runs the normal Linux installer (installer/install.sh) inside it,
#   4. makes a "play" script that starts the game (natively, or inside the container if SteamOS
#      is too old for the built program) and adds it to Steam as a non-Steam game.
#
# Run it in Desktop Mode: right-click INSTALL_STEAMDECK.sh > Run in Konsole (or double-click > Execute).
# Running it again after an update only redoes what is needed.
set -u

here="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
box=twneo-build
image=docker.io/library/ubuntu:24.04
play="$here/TroubleWitchesNeo.sh"

# Started by a double-click without a terminal: reopen in Konsole so the progress is visible.
if [ ! -t 1 ] && [ -z "${TWNEO_IN_TERMINAL:-}" ] && command -v konsole >/dev/null 2>&1; then
  TWNEO_IN_TERMINAL=1 exec konsole --hold -e bash "$here/$(basename "$0")" "$@"
fi

C_CYAN=$'\e[36m'; C_GREEN=$'\e[32m'; C_YELLOW=$'\e[33m'; C_RED=$'\e[31m'; C_OFF=$'\e[0m'
L() { printf '%s%s%s\n' "${2:-}" "$1" "$C_OFF"; }
Fail() { L ''; L "ERROR: $1" "$C_RED"; L 'Press Enter to close.'; read -r _ || true; exit 1; }

L ''
L 'Trouble Witches Neo! Recomp - Steam Deck installer' "$C_CYAN"
L 'This works in Desktop Mode. The first install takes about 20 to 50 minutes.'
L 'It is UNTESTED on a real Steam Deck: if something fails, please report it on GitHub with the log.' "$C_YELLOW"

# --- Checks ------------------------------------------------------------------------------------
case "$here" in
  "$HOME"/*) ;;
  *) Fail "Move the TroubleWitchesNeoRecomp folder somewhere inside your home folder ($HOME), for example $HOME/Games, and run this again. (The build container can only see your home folder.)" ;;
esac
command -v distrobox >/dev/null 2>&1 ||
  Fail 'Distrobox was not found. It comes with SteamOS 3.5 and newer: update SteamOS (Settings > System > Software Updates) and run this again.'
command -v podman >/dev/null 2>&1 || command -v docker >/dev/null 2>&1 ||
  Fail 'Podman was not found. It comes with SteamOS 3.5 and newer: update SteamOS and run this again.'
free_kb="$(df -Pk "$here" | awk 'NR==2 {print $4}')"
[ "${free_kb:-0}" -lt 6000000 ] && L 'Warning: less than 6 GB free here; the install may run out of space.' "$C_YELLOW"

in_box() { distrobox enter "$box" -- "$@"; }

# --- 1. Game files (picked here, in SteamOS) ----------------------------------------------------
args=()
if [ -x "$here/twneo" ] && [ -f "$here/game/default.xex" ] && [ "$*" = "" ]; then
  L ''
  L '[1/4] The game is already installed here: only checking the build and Steam entry.' "$C_CYAN"
  need_files=0
else
  need_files=1
  L ''
  L '[1/4] Select your game files' "$C_CYAN"
  if [ $# -gt 0 ]; then
    args=("$@")   # e.g. --game <file> --dlc <file>
  else
    L 'In the window that opens, select the game file (about 990 MB, in 584109B8/000D0000)'
    L 'and, if you have it, the Luca DLC (60 KB, in 584109B8/00000002). Hold Ctrl to select both.'
    picked=()
    if command -v kdialog >/dev/null 2>&1; then
      mapfile -t picked < <(kdialog --getopenfilename "$HOME" --multiple --separate-output \
        --title 'Select the Trouble Witches Neo! files: the game (about 990 MB) and the Luca DLC (60 KB)' 2>/dev/null)
    elif command -v zenity >/dev/null 2>&1; then
      mapfile -t picked < <(zenity --file-selection --multiple --separator=$'\n' \
        --title='Select the Trouble Witches Neo! files: the game (about 990 MB) and the Luca DLC (60 KB)' 2>/dev/null)
    else
      read -r -p 'Path of the game file (about 990 MB): ' p && picked+=("$p")
      read -r -p 'Path of the Luca DLC file (60 KB), or Enter for none: ' p && [ -n "$p" ] && picked+=("$p")
    fi
    for p in "${picked[@]}"; do
      [ -f "$p" ] || continue
      if [ "$(stat -c %s "$p")" -gt 100000000 ]; then args+=(--game "$p"); else args+=(--dlc "$p"); fi
    done
    [ ${#args[@]} -eq 0 ] && Fail 'No game file was selected.'
  fi
  # Files on the SD card or a USB drive: the container sees the host's paths under /run/host.
  for i in "${!args[@]}"; do
    a="${args[$i]}"
    case "$a" in --*) continue ;; esac
    case "$a" in "$HOME"/*) ;; /*) args[$i]="/run/host$a" ;; esac
  done
fi

# --- 2. Build container ---------------------------------------------------------------------------
L ''
L '[2/4] Preparing the build container (only the first time; downloads about 600 MB)' "$C_CYAN"
if ! distrobox list 2>/dev/null | grep -qw "$box"; then
  distrobox create --yes --name "$box" --image "$image" || Fail 'The container could not be created. Check your internet connection and try again.'
fi
in_box bash -c 'command -v clang++-20 >/dev/null && command -v cmake >/dev/null && command -v ninja >/dev/null && command -v python3 >/dev/null' 2>/dev/null || {
  in_box sudo apt-get update &&
  in_box sudo env DEBIAN_FRONTEND=noninteractive apt-get install -y clang-20 cmake ninja-build python3 \
    libvulkan1 mesa-vulkan-drivers libasound2t64 libpulse0 libx11-6 libxext6 libxcursor1 libxi6 \
    libxrandr2 libxss1 libxkbcommon0 libwayland-client0 libwayland-cursor0 libwayland-egl1 libdecor-0-0 libudev1
} || Fail 'The build tools could not be installed in the container. Check your internet connection and try again.'
L 'Container ready.' "$C_GREEN"

# --- 3. Install and recompile ----------------------------------------------------------------------
if [ $need_files = 1 ] || [ ! -x "$here/twneo" ]; then
  L ''
  L '[3/4] Extracting and recompiling the game (10 to 40 minutes; the fan may get loud)' "$C_CYAN"
  in_box bash "$here/installer/install.sh" "${args[@]}" || Fail "The install did not finish. The details are in $here/logs."
fi
[ -x "$here/twneo" ] || Fail 'twneo was not built.'

# --- 4. Play script and Steam ------------------------------------------------------------------------
L ''
L '[4/4] Play script and Steam entry' "$C_CYAN"
if ldd "$here/twneo" 2>&1 | grep -q 'GLIBCXX\|CXXABI\|GCC_'; then
  # SteamOS has an older C++ runtime: put the container's copy next to the game ($ORIGIN is searched first).
  in_box bash -c 'for l in libstdc++.so.6 libgcc_s.so.1; do cp -fL "$(gcc -print-file-name=$l 2>/dev/null || true)" "$0/" 2>/dev/null || cp -fL /usr/lib/x86_64-linux-gnu/$l "$0/"; done' "$here"
fi
if ldd "$here/twneo" 2>&1 | grep -q 'not found'; then
  mode=container
  L 'This SteamOS is older than the program needs: the game will run inside the container.' "$C_YELLOW"
else
  mode=native
fi
{
  echo '#!/usr/bin/env bash'
  echo '# Starts Trouble Witches Neo! Recomp (made by INSTALL_STEAMDECK.sh).'
  echo 'cd "$(dirname "$(readlink -f "$0")")" || exit 1'
  if [ $mode = native ]; then
    echo 'exec ./twneo "$@"'
  else
    echo "exec distrobox enter $box -- bash -c 'cd \"\$0\" && exec ./twneo' \"\$PWD\""
  fi
} > "$play"
chmod +x "$play"

apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
mkdir -p "$apps"
cat > "$apps/trouble-witches-neo-recomp.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Trouble Witches Neo!
Comment=Trouble Witches Neo! Recomp
Exec="$play"
Path=$here
Icon=$here/installer/icon.png
Terminal=false
Categories=Game;
EOF

added=0
if command -v steamos-add-to-steam >/dev/null 2>&1 && [ ! -f "$here/.added_to_steam" ]; then
  if steamos-add-to-steam "$play" >/dev/null 2>&1; then added=1; touch "$here/.added_to_steam"; fi
fi

L ''
L 'Done!' "$C_GREEN"
if [ $added = 1 ]; then
  L 'The game was added to Steam as "TroubleWitchesNeo.sh" (you can rename it in its Steam properties).' "$C_GREEN"
elif [ -f "$here/.added_to_steam" ]; then
  L 'It is already in your Steam library.' "$C_GREEN"
else
  L 'To play in Game Mode, add it to Steam: Steam > Games > Add a Non-Steam Game > Browse >' "$C_YELLOW"
  L "  $play" "$C_YELLOW"
fi
L 'Go back to Game Mode and start it from your library (under Non-Steam).'
L 'Controls: the Deck controls work like an Xbox controller. The settings menu opens with L3 + R3.'
L 'Press Enter to close.'
read -r _ || true
