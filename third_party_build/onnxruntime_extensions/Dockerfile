# Dockerfile to build onnxruntime-extensions (libortextensions.so) for Linux x86_64
FROM ubuntu:24.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

# Install build essentials and dependencies (Ubuntu 24.04 provides CMake 3.28+)
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    git \
    python3 \
    python3-dev \
    python3-pip \
    ca-certificates \
    wget \
    pkg-config \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace

# Clone onnxruntime-extensions with all submodules
ARG ORT_EXT_BRANCH=main
RUN git clone --recurse-submodules --depth 1 -b ${ORT_EXT_BRANCH} https://github.com/microsoft/onnxruntime-extensions.git onnxruntime-extensions

WORKDIR /workspace/onnxruntime-extensions

# Build shared library (.so) using CMake with Ninja
RUN cmake -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DOCOS_BUILD_SHARED_LIB=ON \
    -DOCOS_ENABLE_STATIC_LIB=OFF \
    -DOCOS_ENABLE_OPENCV_CODECS=OFF

RUN cmake --build build --config Release

# Prepare output directory with .so and headers
RUN mkdir -p /export/lib /export/include \
    && find build/ -name "libortextensions.so*" -exec cp -P {} /export/lib/ \; \
    && cp -r include/* /export/include/ \
    && strip --strip-all /export/lib/libortextensions.so || true

# Default entrypoint copies artifacts to /output volume mount
VOLUME ["/output"]
CMD ["sh", "-c", "cp -rv /export/* /output/ && echo 'Build successful! Artifacts copied to output directory.'"]
