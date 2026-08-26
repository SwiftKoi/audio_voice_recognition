# Dockerfile to build sherpa-onnx (libsherpa-onnx-c-api.so & libonnxruntime.so) for Linux x86_64
FROM ubuntu:24.04 AS builder

ENV DEBIAN_FRONTEND=noninteractive

# Install build dependencies
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    ninja-build \
    git \
    wget \
    unzip \
    tar \
    ca-certificates \
    pkg-config \
    libasound2-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace

# Clone sherpa-onnx repository
ARG SHERPA_ONNX_TAG=v1.13.6
RUN git clone --depth 1 -b ${SHERPA_ONNX_TAG} https://github.com/k2-fsa/sherpa-onnx.git sherpa-onnx

WORKDIR /workspace/sherpa-onnx

# Configure and compile with C-API and Shared Libraries enabled
RUN cmake -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=ON \
    -DSHERPA_ONNX_ENABLE_C_API=ON \
    -DSHERPA_ONNX_ENABLE_BINARY=OFF \
    -DSHERPA_ONNX_ENABLE_TESTS=OFF \
    -DSHERPA_ONNX_ENABLE_PYTHON=OFF \
    -DCMAKE_INSTALL_PREFIX=/export

RUN cmake --build build --config Release
RUN cmake --install build

# Ensure all relevant .so files (sherpa-onnx, onnxruntime, etc.) are gathered in /export/lib
RUN mkdir -p /export/lib /export/include \
    && find build/ -name "*.so*" -exec cp -Pn {} /export/lib/ \; 2>/dev/null || true \
    && find /export/lib -name "*.so" -exec strip --strip-unneeded {} \; 2>/dev/null || true

# Verification
RUN ls -la /export/lib/

# Default entrypoint copies artifacts to /output volume mount
VOLUME ["/output"]
CMD ["sh", "-c", "cp -rv /export/* /output/ && echo 'Build successful! Sherpa-ONNX artifacts copied to output directory.'"]
