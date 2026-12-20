# A Linux build and measurement environment that mirrors the L1 linux-x64 row
# (.github/workflows/cross-platform.yml with .github/actions/native-setup).
# Used to measure on Linux where the gate decides (kernel migration plan U8:
# a Docker Linux container is the gate machine; it runs under the host's VM).
# Versions are the ones the L1 row used (run 48144220737, 2026-12-08): the
# hosted ubuntu-24.04 image's cmake 3.31.6 and Python 3.12.3, apt gcc-14
# 14.2.0 and ninja-build 1.11.1, and gcc-14's 14.2.0-4ubuntu2~24.04.2, which the
# row installs since ~24.04.1 left the archive (run 50664688374, 2026-12-21), and Go 1.24.13 (setup-go reads go.mod's
# go 1.24). When the L1 row changes, change this file with it. Nothing in CI
# uses this file; tests/common/mutation/container_run.py builds its image.
FROM ubuntu:24.04@sha256:2198e4c65076e9cb0b3d695219df667c0e3b0072da64ca3c2648aca17dcecaf5

ARG CMAKE_VERSION=3.31.6
ARG GO_VERSION=1.24.13
ENV DEBIAN_FRONTEND=noninteractive

# The native-setup package list, plus what the hosted image already carries
# (git, curl, python3, procps for ps), and ccache: the local check and the
# mutation runs share one compiler cache on the host (L1 does not use this
# image; v8-arch-gyo2-harness-mutation-cost 4.2). Its version is recorded in
# each seed's versions.json.
RUN apt-get update && apt-get install -y --no-install-recommends \
        gcc-14=14.2.0-4ubuntu2~24.04.2 g++-14=14.2.0-4ubuntu2~24.04.2 ninja-build=1.11.1-2 pkg-config \
        libasound2-dev libpulse-dev libudev-dev libx11-dev libxext-dev \
        libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev \
        libxkbcommon-dev libwayland-dev wayland-protocols libdecor-0-dev \
        libdrm-dev libgbm-dev libegl1-mesa-dev libgl1-mesa-dev libdbus-1-dev \
        mesa-vulkan-drivers vulkan-tools xvfb xauth \
        ca-certificates curl git python3 procps make \
        ccache \
    && rm -rf /var/lib/apt/lists/*

RUN curl -fsSL "https://github.com/Kitware/CMake/releases/download/v${CMAKE_VERSION}/cmake-${CMAKE_VERSION}-linux-x86_64.tar.gz" \
        | tar -xz -C /opt && ln -s /opt/cmake-${CMAKE_VERSION}-linux-x86_64/bin/* /usr/local/bin/ \
    && curl -fsSL "https://go.dev/dl/go${GO_VERSION}.linux-amd64.tar.gz" | tar -xz -C /usr/local \
    && ln -s /usr/local/go/bin/go /usr/local/bin/go

ENV CC=gcc-14 CXX=g++-14
WORKDIR /work
