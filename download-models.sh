#!/usr/bin/env bash

set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
models_dir="${script_dir}/VoiceCore/models"
download_dir="$(mktemp -d)"

cleanup() {
    rm -rf -- "${download_dir}"
}
trap cleanup EXIT

for command_name in curl unzip; do
    if ! command -v "${command_name}" >/dev/null 2>&1; then
        echo "Required command not found: ${command_name}" >&2
        exit 1
    fi
done

mkdir -p -- "${models_dir}"

download_model() {
    local model_name="$1"
    local model_url="$2"
    local target_dir="${models_dir}/${model_name}"
    local archive_path="${download_dir}/${model_name}.zip"
    local extract_dir="${download_dir}/${model_name}"

    if [[ -f "${target_dir}/am/final.mdl" ]]; then
        echo "Already installed: ${model_name}"
        return
    fi

    if [[ -e "${target_dir}" ]]; then
        echo "Model directory exists but is incomplete: ${target_dir}" >&2
        exit 1
    fi

    echo "Downloading ${model_name}..."
    curl --fail --location --retry 3 --output "${archive_path}" "${model_url}"

    mkdir -p -- "${extract_dir}"
    unzip -q "${archive_path}" -d "${extract_dir}"

    if [[ ! -f "${extract_dir}/${model_name}/am/final.mdl" ]]; then
        echo "Downloaded archive has an unexpected layout: ${model_name}" >&2
        exit 1
    fi

    mv -- "${extract_dir}/${model_name}" "${target_dir}"
    echo "Installed: ${target_dir}"
}

download_model \
    "vosk-model-small-en-us-0.15" \
    "https://alphacephei.com/vosk/models/vosk-model-small-en-us-0.15.zip"

download_model \
    "vosk-model-small-ru-0.22" \
    "https://alphacephei.com/vosk/models/vosk-model-small-ru-0.22.zip"

download_model \
    "vosk-model-small-pl-0.22" \
    "https://alphacephei.com/vosk/models/vosk-model-small-pl-0.22.zip"

echo "All Vosk models are installed."
