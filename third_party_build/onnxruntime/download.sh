#!/usr/bin/env bash

set -euo pipefail

readonly ORT_VERSION="1.28.1"
readonly ORT_PACKAGE="onnxruntime-linux-x64-${ORT_VERSION}"
readonly ORT_URL="https://github.com/microsoft/onnxruntime/releases/download/v${ORT_VERSION}/${ORT_PACKAGE}.tgz"

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
target_dir="${script_dir}/${ORT_PACKAGE}"
temporary_dir="$(mktemp -d)"

cleanup() {
    rm -rf -- "${temporary_dir}"
}
trap cleanup EXIT

for command_name in curl tar; do
    if ! command -v "${command_name}" >/dev/null 2>&1; then
        echo "Required command not found: ${command_name}" >&2
        exit 1
    fi
done

if [[ -f "${target_dir}/lib/libonnxruntime.so.${ORT_VERSION}" &&
      -f "${target_dir}/include/onnxruntime_cxx_api.h" ]]; then
    echo "ONNX Runtime ${ORT_VERSION} is already installed: ${target_dir}"
    exit 0
fi

if [[ -e "${target_dir}" ]]; then
    echo "ONNX Runtime directory exists but is incomplete: ${target_dir}" >&2
    exit 1
fi

archive_path="${temporary_dir}/${ORT_PACKAGE}.tgz"

echo "Downloading ONNX Runtime ${ORT_VERSION}..."
curl --fail --location --retry 3 --output "${archive_path}" "${ORT_URL}"

echo "Extracting ${ORT_PACKAGE}..."
tar -xzf "${archive_path}" -C "${temporary_dir}"

extracted_dir="${temporary_dir}/${ORT_PACKAGE}"
if [[ ! -f "${extracted_dir}/lib/libonnxruntime.so.${ORT_VERSION}" ||
      ! -f "${extracted_dir}/include/onnxruntime_cxx_api.h" ]]; then
    echo "Downloaded archive has an unexpected layout." >&2
    exit 1
fi

mv -- "${extracted_dir}" "${target_dir}"
echo "ONNX Runtime ${ORT_VERSION} installed: ${target_dir}"
