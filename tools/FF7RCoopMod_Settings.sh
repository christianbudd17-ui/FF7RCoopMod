#!/bin/sh
# Linux: starts the settings app (FF7RCoopMod_Settings.pyw) with Python 3. Keep this file next to the .pyw.
# Double-click it (choose "Run" if asked) or run:  sh FF7RCoopMod_Settings.sh
cd "$(dirname "$0")" || exit 1
if ! command -v python3 >/dev/null 2>&1; then
  echo "Python 3 is needed:  sudo apt install python3 python3-tk   (Fedora: sudo dnf install python3 python3-tkinter)"
  exit 1
fi
if ! python3 -c "import tkinter" 2>/dev/null; then
  echo "Tk for Python is needed:  sudo apt install python3-tk   (Fedora: sudo dnf install python3-tkinter; Arch: sudo pacman -S tk)"
  exit 1
fi
exec python3 FF7RCoopMod_Settings.pyw "$@"
