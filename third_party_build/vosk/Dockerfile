# Dockerfile to build latest libvosk.so (and Kaldi) from source for Linux x86_64
FROM ubuntu:22.04 AS kaldi-builder

ENV DEBIAN_FRONTEND=noninteractive

# Install dependencies for building OpenBLAS, OpenFST, and Kaldi
RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    gfortran \
    automake \
    autoconf \
    libtool \
    cmake \
    git \
    wget \
    ca-certificates \
    python3 \
    pkg-config \
    bison \
    flex \
    zlib1g-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /opt

# 1. Clone Kaldi (alphacep vosk branch)
RUN git clone -b vosk --depth 1 https://github.com/alphacep/kaldi /opt/kaldi

# 2. Build OpenBLAS (CBLAS)
WORKDIR /opt/kaldi/tools
RUN git clone -b v0.3.20 --depth 1 https://github.com/xianyi/OpenBLAS \
    && make -C OpenBLAS ONLY_CBLAS=1 DYNAMIC_ARCH=1 USE_LOCKING=1 USE_THREAD=0 -j$(nproc) all \
    && make -C OpenBLAS PREFIX=/opt/kaldi/tools/OpenBLAS/install install

# 3. Build CLAPACK
WORKDIR /opt/kaldi/tools
RUN git clone -b v3.2.1 --depth 1 https://github.com/alphacep/clapack \
    && mkdir -p clapack/BUILD && cd clapack/BUILD \
    && cmake .. \
    && make -j$(nproc) -C F2CLIBS \
    && make -j$(nproc) -C BLAS \
    && make -j$(nproc) -C SRC \
    && find . -name "*.a" -exec cp -t /opt/kaldi/tools/OpenBLAS/install/lib {} +

# 4. Build OpenFST
WORKDIR /opt/kaldi/tools
RUN git clone --depth 1 https://github.com/alphacep/openfst openfst \
    && cd openfst \
    && autoreconf -i \
    && CFLAGS="-g -O3 -fPIC" CXXFLAGS="-g -O3 -fPIC" ./configure --prefix=/opt/kaldi/tools/openfst --enable-static --enable-shared --enable-far --enable-ngram-fsts --enable-lookahead-fsts --with-pic --disable-bin \
    && make -j$(nproc) && make install

# 5. Configure & Compile Kaldi online2 and rnnlm
WORKDIR /opt/kaldi/src
RUN ./configure --mathlib=OPENBLAS_CLAPACK --shared --use-cuda=no \
    && sed -i 's: -O1 : -O3 :g' kaldi.mk \
    && make -j$(nproc) online2 rnnlm \
    && find /opt/kaldi -name "*.o" -exec rm {} \;

# =========================================================================
# Stage 2: Build Vosk shared library from local source
# =========================================================================
FROM kaldi-builder AS vosk-builder

WORKDIR /opt
COPY vosk-api /opt/vosk-api

WORKDIR /opt/vosk-api/src
RUN make -j$(nproc) KALDI_ROOT=/opt/kaldi EXTRA_CFLAGS="-fPIC"

# Prepare exports
RUN mkdir -p /export/lib /export/include \
    && cp libvosk.so /export/lib/ \
    && cp vosk_api.h /export/include/ \
    && strip --strip-unneeded /export/lib/libvosk.so

# Default entrypoint copies artifacts to /output volume mount
VOLUME ["/output"]
CMD ["sh", "-c", "cp -rv /export/* /output/ && echo 'Build successful! libvosk.so copied to output directory.'"]
