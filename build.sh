#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
IMAGE_NAME="voice1c-dev-env:latest"
BUNDLE_DIR="${SCRIPT_DIR}/build/bundle/Release"
OUTPUT_DIR="${SCRIPT_DIR}/out/bundle/Release"

USER_UID=$(id -u)
USER_GID=$(id -g)

# 1. Stage prepared third-party dependencies into VoiceCore
"${SCRIPT_DIR}/third_party_build/prepare.sh"

# 2. Build the toolchain container once if it doesn't exist
if ! docker image inspect "${IMAGE_NAME}" >/dev/null 2>&1; then
    echo "==> Toolchain image '${IMAGE_NAME}' not found. Building it once..."
    docker build -t "${IMAGE_NAME}" -f "${SCRIPT_DIR}/Dockerfile" "${SCRIPT_DIR}"
fi

# 3. Ensure directories exist with correct host permissions
mkdir -p "${SCRIPT_DIR}/build" "${OUTPUT_DIR}"

# 4. Run CMake & Ninja inside the container directly against mounted workspace
echo "==> Running incremental build via container..."
docker run --rm \
    -v "${SCRIPT_DIR}:/workspace" \
    -w /workspace \
    --user "${USER_UID}:${USER_GID}" \
    "${IMAGE_NAME}" \
    sh -c "cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C build bundle_release"

# 5. Sync bundle output to out/bundle/Release
mkdir -p "${OUTPUT_DIR}"
cp -ru "${BUNDLE_DIR}/"* "${OUTPUT_DIR}/"

echo ""
echo "==> Build complete! Output bundle is in:"
echo "    ${OUTPUT_DIR}"
echo "    ${BUNDLE_DIR}"
