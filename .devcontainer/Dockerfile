FROM mcr.microsoft.com/devcontainers/cpp:ubuntu-24.04

# C toolchain extras + everything SDL3 needs to build its Linux backends
# (X11, Wayland, KMS/DRM, PipeWire/Pulse/ALSA, evdev). The backends are
# dlopen'd at runtime, so a binary built here also runs on a host that has
# none of the -dev packages.
RUN apt-get update && export DEBIAN_FRONTEND=noninteractive && apt-get install -y --no-install-recommends \
    cmake ninja-build pkg-config git gdb valgrind clang-format \
    python3 \
    libasound2-dev libpulse-dev libpipewire-0.3-dev \
    libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
    libxkbcommon-dev libwayland-dev libdecor-0-dev wayland-protocols \
    libdrm-dev libgbm-dev libgl1-mesa-dev libgles2-mesa-dev libegl1-mesa-dev \
    libdbus-1-dev libudev-dev \
    mesa-utils \
    && apt-get clean && rm -rf /var/lib/apt/lists/*

# Ground-truth rig: run the original DOS game (SKYROADS.EXE) headless and screenshot it.
# dosbox-x (exact framebuffer screenshots + debugger), Xvfb + xdotool for
# unattended key input, ImageMagick for cropping/diffing.
RUN apt-get update && export DEBIAN_FRONTEND=noninteractive && apt-get install -y --no-install-recommends \
    dosbox-x xvfb xdotool x11-utils imagemagick libcap2-bin \
    && setcap -r /usr/bin/dosbox-x \
    && apt-get clean && rm -rf /var/lib/apt/lists/*
