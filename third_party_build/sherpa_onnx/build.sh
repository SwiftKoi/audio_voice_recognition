#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUTPUT_DIR="${SCRIPT_DIR}/output"

echo "==> Creating output directory at: ${OUTPUT_DIR}"
mkdir -p "${OUTPUT_DIR}"

echo "==> Building Docker image 'sherpa-onnx-builder'..."
docker build -t sherpa-onnx-builder -f "${SCRIPT_DIR}/Dockerfile" "${SCRIPT_DIR}"

echo "==> Extracting build artifacts into ${OUTPUT_DIR}..."
docker run --rm -v "${OUTPUT_DIR}:/output" sherpa-onnx-builder

echo "==> Output contents:"
ls -la "${OUTPUT_DIR}/lib"
ls -la "${OUTPUT_DIR}/include"

echo ""
echo "Done! You can find libsherpa-onnx-c-api.so and libonnxruntime.so in: ${OUTPUT_DIR}/lib/"
