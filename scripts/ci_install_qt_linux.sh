#!/usr/bin/env bash
# Install a shared Qt 6.5+ (Widgets + Svg) for Linux CI.
# Ubuntu 24.04 apt still ships Qt 6.4, which is too old for QStyleHints::colorScheme.
set -euo pipefail

sudo apt-get update
sudo apt-get install -y \
  python3-pip \
  python3-venv \
  libgl1-mesa-dev \
  libegl1 \
  libfontconfig1 \
  libdbus-1-3 \
  libxkbcommon0 \
  libxkbcommon-x11-0 \
  libxcb-cursor0 \
  libxcb-icccm4 \
  libxcb-image0 \
  libxcb-keysyms1 \
  libxcb-randr0 \
  libxcb-render-util0 \
  libxcb-shape0 \
  libxcb-xfixes0 \
  libxcb-xinerama0

VENV="${RUNNER_TEMP:-/tmp}/aqt-venv"
QT_ROOT="${RUNNER_TEMP:-/tmp}/qt"
python3 -m venv "$VENV"
# Pin the client. qtsvg is a base archive of the Qt 6.8 desktop install, not an
# aqt module; `-m qtsvg` makes aqt 3.3.0 abort with "packages ['qtsvg'] were not found".
"$VENV/bin/pip" install --disable-pip-version-check 'aqtinstall==3.3.0'
"$VENV/bin/aqt" install-qt linux desktop 6.8.3 linux_gcc_64 --outputdir "$QT_ROOT"

PREFIX="$QT_ROOT/6.8.3/gcc_64"
if [[ ! -d "$PREFIX" ]]; then
  echo "Qt prefix not found at $PREFIX" >&2
  exit 1
fi
echo "CMAKE_PREFIX_PATH=$PREFIX" >> "${GITHUB_ENV:?GITHUB_ENV is required}"
echo "LD_LIBRARY_PATH=$PREFIX/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" >> "$GITHUB_ENV"
