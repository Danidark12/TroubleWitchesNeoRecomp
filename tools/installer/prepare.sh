#!/usr/bin/env bash
# RecompLauncher's setup step on Linux (see recomplauncher.json): installs the game here from the
# player's files, without questions. Players without RecompLauncher use INSTALL.sh.
exec bash "$(dirname "$(readlink -f "$0")")/install.sh" --launcher "$@"
