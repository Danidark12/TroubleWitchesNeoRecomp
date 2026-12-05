#!/usr/bin/env bash
# RecompLauncher's setup step on Linux (see recomplauncher.json): installs the game here from the
# player's files, without questions. Players without RecompLauncher use INSTALL.sh.

# When the launcher runs as an AppImage, its own library and Python paths leak into this process
# and can break clang, cmake and python3: drop them and its folders from PATH.
if [ -n "${APPDIR:-}" ]; then
  PATH="$(printf '%s' "$PATH" | tr ':' '\n' | grep -v -F "$APPDIR" | paste -sd: -)"
  export PATH
fi
unset LD_LIBRARY_PATH LD_PRELOAD PYTHONHOME PYTHONPATH PERLLIB GSETTINGS_SCHEMA_DIR QT_PLUGIN_PATH \
      GDK_PIXBUF_MODULE_FILE APPIMAGE_EXTRACT_AND_RUN 2>/dev/null
exec bash "$(dirname "$(readlink -f "$0")")/install.sh" --launcher "$@"
