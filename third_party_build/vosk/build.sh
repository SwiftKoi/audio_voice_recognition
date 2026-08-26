#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUTPUT_DIR="${SCRIPT_DIR}/output"

echo "==> Creating output directory at: ${OUTPUT_DIR}"
mkdir -p "${OUTPUT_DIR}"

echo "==> Building Docker image 'vosk-builder' (compiles Kaldi + libvosk.so)..."
docker build -t vosk-builder -f "${SCRIPT_DIR}/Dockerfile" "${SCRIPT_DIR}"

echo "==> Extracting build artifacts into ${OUTPUT_DIR}..."
docker run --rm -v "${OUTPUT_DIR}:/output" vosk-builder

echo "==> Output contents:"
ls -la "${OUTPUT_DIR}/lib"
ls -la "${OUTPUT_DIR}/include"

echo ""
echo "Done! You can find libvosk.so in: ${OUTPUT_DIR}/lib/"
