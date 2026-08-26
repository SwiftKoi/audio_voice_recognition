# =========================================================================
# Voice1C Linux Build Toolchain Environment
# =========================================================================
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive

# Install all development libraries, compilers, and toolchains
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    git \
    wget \
    unzip \
    tar \
    pkg-config \
    ca-certificates \
    libasound2-dev \
    libpulse-dev \
    libcurl4-openssl-dev \
    libssl-dev \
    libglfw3-dev \
    libgl1-mesa-dev \
    libx11-dev \
    libxrandr-dev \
    libxinerama-dev \
    libxcursor-dev \
    libxi-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace
