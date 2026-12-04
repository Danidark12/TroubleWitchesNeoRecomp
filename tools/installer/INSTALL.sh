#!/usr/bin/env bash
# Trouble Witches Neo! Recomp - Linux installer. Run it from a terminal: ./INSTALL.sh
# (or: bash INSTALL.sh). Options: see installer/install.sh.
exec bash "$(dirname "$(readlink -f "$0")")/installer/install.sh" "$@"
