#!/usr/bin/env bash

set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
models_dir="${script_dir}/VoiceCore/models"
download_dir="$(mktemp -d)"

cleanup() {
    rm -rf -- "${download_dir}"
}
trap cleanup EXIT

for command_name in curl sha256sum unzip; do
    if ! command -v "${command_name}" >/dev/null 2>&1; then
        echo "Required command not found: ${command_name}" >&2
        exit 1
    fi
done

mkdir -p -- "${models_dir}"

download_silero_vad() {
    local model_url="https://github.com/k2-fsa/sherpa-onnx/releases/download/asr-models/silero_vad.onnx"
    local expected_sha256="9e2449e1087496d8d4caba907f23e0bd3f78d91fa552479bb9c23ac09cbb1fd6"
    local target_dir="${models_dir}/silero_vad"
    local target_path="${target_dir}/silero_vad.onnx"
    local download_path="${download_dir}/silero_vad.onnx"

    if [[ -f "${target_path}" ]]; then
        if echo "${expected_sha256}  ${target_path}" | sha256sum --check --status; then
            echo "Already installed: silero_vad"
            return
        fi

        echo "Existing Silero VAD model has an unexpected checksum: ${target_path}" >&2
        exit 1
    fi

    if [[ -e "${target_dir}" ]]; then
        echo "Model directory exists but is incomplete: ${target_dir}" >&2
        exit 1
    fi

    echo "Downloading silero_vad..."
    curl --fail --location --retry 3 --output "${download_path}" "${model_url}"

    if ! echo "${expected_sha256}  ${download_path}" | sha256sum --check --status; then
        echo "Downloaded Silero VAD model failed checksum verification." >&2
        exit 1
    fi

    mkdir -p -- "${target_dir}"
    mv -- "${download_path}" "${target_path}"
    echo "Installed: ${target_path}"
}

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

download_silero_vad

download_model \
    "vosk-model-small-en-us-0.15" \
    "https://alphacephei.com/vosk/models/vosk-model-small-en-us-0.15.zip"

download_model \
    "vosk-model-small-ru-0.22" \
    "https://alphacephei.com/vosk/models/vosk-model-small-ru-0.22.zip"

download_model \
    "vosk-model-small-pl-0.22" \
    "https://alphacephei.com/vosk/models/vosk-model-small-pl-0.22.zip"

echo "All required public models are installed."
