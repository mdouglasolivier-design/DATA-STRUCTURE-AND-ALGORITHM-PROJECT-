#!/usr/bin/env bash
# One-time environment setup for Ubuntu (WSL2 or native).  Run:  bash setup_env.sh
set -e
echo ">> Installing compiler, build tools, debugger, GTK3 (for the UI), valgrind, zip ..."
sudo apt update
sudo apt install -y build-essential gdb make pkg-config libgtk-3-dev valgrind zip x11-apps

echo
echo ">> Versions"
gcc --version | head -1
make --version | head -1
echo "GTK3: $(pkg-config --modversion gtk+-3.0)"

echo
if [ -n "$DISPLAY" ] || [ -n "$WAYLAND_DISPLAY" ]; then
  echo ">> GUI display found (DISPLAY=$DISPLAY WAYLAND_DISPLAY=$WAYLAND_DISPLAY). Test it with:  xclock"
else
  echo ">> No display found. In WSL run 'wsl --update' from Windows PowerShell (WSLg), then reopen Ubuntu."
  echo "   The console programs (moisture_cli, converter_cli) work without a display."
fi
echo "Done. Next:  make   (then ./moisture_gui and ./converter_gui)"
