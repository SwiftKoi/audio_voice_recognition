#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUTPUT_DIR="${SCRIPT_DIR}/output"

echo "==> Creating output directory at: ${OUTPUT_DIR}"
mkdir -p "${OUTPUT_DIR}"

echo "==> Building Docker image 'ort-extensions-builder'..."
docker build -t ort-extensions-builder -f "${SCRIPT_DIR}/Dockerfile" "${SCRIPT_DIR}"

echo "==> Extracting build artifacts into ${OUTPUT_DIR}..."
docker run --rm -v "${OUTPUT_DIR}:/output" ort-extensions-builder

echo "==> Output contents:"
ls -la "${OUTPUT_DIR}/lib"
ls -la "${OUTPUT_DIR}/include"

echo ""
echo "Done! You can find libortextensions.so in: ${OUTPUT_DIR}/lib/"
