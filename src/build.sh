#!/bin/sh
# Needs only: pip install ziglang   (works on Windows, macOS and Linux)
set -e
python3 -m ziglang cc -target x86_64-windows-gnu -O2 -std=gnu11 -municode -Wl,--subsystem,windows -s -fno-sanitize=undefined \
  win.c engine.c app.rc -o Saturn48.exe -lgdi32 -luser32 -lcomctl32 -lcomdlg32 -lwinmm -lshell32 -lole32 -luuid -lwininet -lgdiplus
