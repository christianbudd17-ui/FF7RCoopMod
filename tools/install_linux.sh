#!/bin/sh
# Linux (Steam + Proton, or Epic through its Linux launcher / Heroic): copies the mod into FINAL FANTASY VII REMAKE's game
# folder and prints what is left to do.
# Usage:  sh install_linux.sh [path to the files to copy]      (default: the "Copy into game folder" folder next to this
#         script's folder - the release zip's Linux folder sits beside it - else this folder)       sh install_linux.sh --uninstall   removes the mod's DLL again.
# It looks in every Steam library (native / Debian-Ubuntu Steam, Flatpak Steam, Snap Steam - libraryfolders.vdf), then in
# Epic installs (Epic's Linux launcher: defaultInstallDir in its app-settings.json, default ~/Games; Heroic: ~/Games/Heroic).
set -e
SUB="steamapps/common/FINAL FANTASY VII REMAKE/End/Binaries/Win64"
HERE=$(cd "$(dirname "$0")" && pwd)
KIND=""

find_steam() {
  for root in "$HOME/.steam/steam" "$HOME/.local/share/Steam" "$HOME/.steam/debian-installation" \
              "$HOME/.var/app/com.valvesoftware.Steam/.local/share/Steam" "$HOME/snap/steam/common/.local/share/Steam"; do
    [ -d "$root/steamapps" ] || continue
    echo "$root"
    vdf="$root/steamapps/libraryfolders.vdf"
    [ -f "$vdf" ] && sed -n 's/^[[:space:]]*"path"[[:space:]]*"\(.*\)".*/\1/p' "$vdf"
  done | while read -r lib; do
    [ -f "$lib/$SUB/ff7remake_.exe" ] && (cd "$lib/$SUB" && pwd -P)
  done | sort -u | head -1
}

find_epic() {
  cfg="$HOME/.local/share/com.epicgames.eglv2/settings/app-settings.json"
  dflt=""
  [ -f "$cfg" ] && dflt=$(sed -n 's/.*"defaultInstallDir"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$cfg" | head -1)
  case "$dflt" in "~"*) dflt="$HOME${dflt#\~}" ;; esac
  for root in "$dflt" "$HOME/Games" "$HOME/Games/Heroic"; do
    [ -n "$root" ] && [ -d "$root" ] || continue
    for exe in "$root"/*/End/Binaries/Win64/ff7remake_.exe; do
      [ -f "$exe" ] && (cd "$(dirname "$exe")" && pwd -P)
    done
  done | head -1
}

GAME=$(find_steam)
[ -n "$GAME" ] && KIND=steam
if [ -z "$GAME" ]; then
  GAME=$(find_epic)
  [ -n "$GAME" ] && KIND=epic
fi
if [ -z "$GAME" ]; then
  echo "Couldn't find FINAL FANTASY VII REMAKE in your Steam libraries or Epic install folders."
  echo "Copy the files by hand into the game's End/Binaries/Win64 folder (the one with ff7remake_.exe in it)."
  exit 1
fi
echo "Game folder ($KIND): $GAME"

if [ "$1" = "--uninstall" ]; then
  rm -f "$GAME/xinput1_3.dll" "$GAME/FF7RCoopMod_xinput1_3_system.dll"
  echo "Removed the mod's DLL (your FF7RCoopMod.ini, profiles and log are left in place)."
  [ "$KIND" = steam ] && echo "Also remove WINEDLLOVERRIDES=\"xinput1_3=n,b\" from the game's Steam launch options."
  exit 0
fi

SRC=${1:-}
[ -z "$SRC" ] && [ -f "$HERE/../Copy into game folder/xinput1_3.dll" ] && SRC="$HERE/../Copy into game folder"
[ -z "$SRC" ] && SRC="$HERE"
[ -f "$SRC/xinput1_3.dll" ] || { echo "xinput1_3.dll not found in: $SRC"; exit 1; }

cp -v "$SRC/xinput1_3.dll" "$GAME/"
[ -d "$SRC/FF7RCoopMod_Profiles" ] && cp -rv "$SRC/FF7RCoopMod_Profiles" "$GAME/"
for f in FF7RCoopMod_Settings.exe FF7RCoopMod_Settings.pyw FF7RCoopMod_Settings.sh; do
  if [ -f "$SRC/$f" ]; then cp -v "$SRC/$f" "$GAME/"; fi
  if [ -f "$HERE/$f" ] && [ "$HERE" != "$SRC" ]; then cp -v "$HERE/$f" "$GAME/"; fi
done
[ -f "$GAME/FF7RCoopMod_Settings.sh" ] && chmod +x "$GAME/FF7RCoopMod_Settings.sh"

echo
if [ "$KIND" = steam ]; then
  cat <<'EOF'
Done. Two things to do in Steam (right-click the game > Properties):
  1. General > Launch Options:   WINEDLLOVERRIDES="xinput1_3=n,b" %command%
     (required - without it Proton ignores the mod)
  2. Controller > Disable Steam Input   (so the mod sees each real controller)
EOF
else
  cat <<'EOF'
Done. One thing left - Wine must load the mod's xinput1_3.dll instead of its own (see the README, "LINUX"):
  Heroic / Lutris / Bottles: add the environment variable  WINEDLLOVERRIDES = xinput1_3=n,b  to the game.
  Epic's own Linux launcher (no launch options): with the game closed, add these two lines to the end of the game's
  Wine prefix file ~/.local/share/com.epicgames.eglv2/compat/compatdata/<long id>/pfx/user.reg  (back it up first):
    [Software\\Wine\\AppDefaults\\ff7remake_.exe\\DllOverrides]
    "xinput1_3"="native,builtin"
EOF
fi
cat <<'EOF'
PlayStation controllers on Ubuntu / Debian also need:  sudo apt install steam-devices   (then replug the pad)
Settings app:  sh FF7RCoopMod_Settings.sh  in the game folder   (needs: sudo apt install python3-tk)
After the first launch, FF7RCoopMod_Coop.log in the game folder shows whether the mod loaded.
EOF
