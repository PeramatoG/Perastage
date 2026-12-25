#!/usr/bin/env bash
set -euo pipefail

platform="${1:-}"

case "$platform" in
  linux|linux-appimage)
    if [ "$(id -u)" -eq 0 ]; then
      apt=(env DEBIAN_FRONTEND=noninteractive TZ=Etc/UTC apt-get)
    elif command -v sudo >/dev/null 2>&1; then
      apt=(sudo env DEBIAN_FRONTEND=noninteractive TZ=Etc/UTC apt-get)
    else
      echo "Linux prerequisites require root or sudo." >&2
      exit 1
    fi

    # Hosted Ubuntu images also carry unrelated vendor feeds. Only the
    # signed Ubuntu archives are needed for these build prerequisites.
    if [[ "$platform" == linux && "${PERASTAGE_UBUNTU_SOURCES_ONLY:-}" == true &&
          -s /etc/apt/sources.list.d/ubuntu.sources ]]; then
      apt+=(-o Dir::Etc::sourcelist=/etc/apt/sources.list.d/ubuntu.sources
            -o Dir::Etc::sourceparts=-)
    fi
    "${apt[@]}" update
    packages=(
      build-essential cmake ninja-build pkg-config gettext autopoint python3-venv \
      autoconf autoconf-archive automake bison libtool libltdl-dev curl unzip zip \
      libx11-dev libxau-dev libxdmcp-dev x11proto-dev libxi-dev libxtst-dev \
      libxrender-dev libfontconfig-dev libgtk-3-dev libglib2.0-dev libsecret-1-dev libudev-dev \
      libpango1.0-dev libatk1.0-dev libcairo2-dev libgdk-pixbuf-2.0-dev \
      libxkbcommon-dev libgl1-mesa-dev libglu1-mesa-dev ripgrep xvfb xauth \
      x11-utils locales mono-complete
    )
    if [ "$platform" = linux-appimage ]; then
      packages+=(gcc-11 g++-11 patchelf imagemagick file desktop-file-utils
        shared-mime-info libglib2.0-bin libgpg-error0 libgcrypt20 xdotool)
    fi
    "${apt[@]}" install -y "${packages[@]}"
    ;;
  macos)
    brew update
    brew install autoconf autoconf-archive automake gettext libtool ninja ripgrep
    command -v mono >/dev/null || brew install mono
    ;;
  *)
    echo "Usage: $0 <linux|macos>" >&2
    exit 2
    ;;
esac
