#!/usr/bin/env bash
# Usage: ./package.sh Group_B_2756791   -> creates ../Group_B_2756791.zip (sources, reports, screenshots; no binaries)
set -e
[ -n "$1" ] || { echo "usage: $0 <Group_Yrgrp_StudentId>"; exit 1; }
make clean >/dev/null
cd ..
rm -rf "$1" "$1.zip"
cp -r "$(basename "$OLDPWD")" "$1"
rm -rf "$1/.git"
zip -rq "$1.zip" "$1"
rm -rf "$1"
echo "Created $(pwd)/$1.zip"
