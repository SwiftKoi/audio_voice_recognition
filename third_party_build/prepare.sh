#!/usr/bin/env bash

set -euo pipefail

script_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
repository_dir="$(cd -- "${script_dir}/.." && pwd)"
voicecore_third_party="${repository_dir}/VoiceCore/third_party"
missing_dependencies=0

all_files_exist() {
    local file_path
    for file_path in "$@"; do
        if [[ ! -e "${file_path}" ]]; then
            return 1
        fi
    done
}

report_missing() {
    local dependency_name="$1"
    local prepare_command="$2"

    echo "Missing prepared dependency: ${dependency_name}" >&2
    echo "Prepare it first with:" >&2
    echo "  ${prepare_command}" >&2
    echo >&2
    missing_dependencies=1
}

stage_onnxruntime() {
    local source_dir="${script_dir}/onnxruntime/onnxruntime-linux-x64-1.28.1"
    local target_dir="${voicecore_third_party}/onnxruntime"

    if all_files_exist \
        "${target_dir}/include/onnxruntime_cxx_api.h" \
        "${target_dir}/lib/libonnxruntime.so" \
        "${target_dir}/lib/libonnxruntime.so.1.28.1"; then
        echo "Ready: ONNX Runtime 1.28.1"
        return
    fi

    if ! all_files_exist \
        "${source_dir}/include/onnxruntime_cxx_api.h" \
        "${source_dir}/lib/libonnxruntime.so" \
        "${source_dir}/lib/libonnxruntime.so.1.28.1"; then
        report_missing "ONNX Runtime 1.28.1" \
            "./third_party_build/onnxruntime/download.sh"
        return
    fi

    echo "Staging ONNX Runtime 1.28.1..."
    mkdir -p -- "${target_dir}/include" "${target_dir}/lib"
    cp -a -- "${source_dir}/include/." "${target_dir}/include/"
    cp -a -- "${source_dir}/lib/." "${target_dir}/lib/"
}

stage_onnxruntime_extensions() {
    local source_dir="${script_dir}/onnxruntime_extensions/output"
    local target_dir="${voicecore_third_party}/onnxruntime-extensions"

    if all_files_exist \
        "${target_dir}/include/ortx_tokenizer.h" \
        "${target_dir}/linux-x64/lib/libortextensions.so"; then
        echo "Ready: ONNX Runtime Extensions"
        return
    fi

    if ! all_files_exist \
        "${source_dir}/include/ortx_tokenizer.h" \
        "${source_dir}/lib/libortextensions.so"; then
        report_missing "ONNX Runtime Extensions" \
            "./third_party_build/onnxruntime_extensions/build.sh"
        return
    fi

    echo "Staging ONNX Runtime Extensions..."
    mkdir -p -- "${target_dir}/include" "${target_dir}/linux-x64/lib"
    cp -a -- "${source_dir}/include/." "${target_dir}/include/"
    cp -a -- "${source_dir}/lib/." "${target_dir}/linux-x64/lib/"
}

stage_sherpa_onnx() {
    local source_dir="${script_dir}/sherpa_onnx/output"
    local target_dir="${voicecore_third_party}/sherpa-onnx-linux-x64"

    if all_files_exist \
        "${target_dir}/include/sherpa-onnx/c-api/c-api.h" \
        "${target_dir}/lib/libsherpa-onnx-c-api.so"; then
        echo "Ready: sherpa-onnx"
        return
    fi

    if ! all_files_exist \
        "${source_dir}/include/sherpa-onnx/c-api/c-api.h" \
        "${source_dir}/lib/libsherpa-onnx-c-api.so"; then
        report_missing "sherpa-onnx" \
            "./third_party_build/sherpa_onnx/build.sh"
        return
    fi

    echo "Staging sherpa-onnx..."
    mkdir -p -- "${target_dir}/include" "${target_dir}/lib"
    cp -a -- "${source_dir}/include/." "${target_dir}/include/"
    cp -a -- "${source_dir}/lib/libsherpa-onnx-c-api.so" "${target_dir}/lib/"
    if [[ -f "${source_dir}/lib/libsherpa-onnx-cxx-api.so" ]]; then
        cp -a -- "${source_dir}/lib/libsherpa-onnx-cxx-api.so" "${target_dir}/lib/"
    fi
}

stage_vosk() {
    local source_dir="${script_dir}/vosk/output"
    local target_dir="${voicecore_third_party}/vosk-linux-x64"

    if all_files_exist \
        "${target_dir}/include/vosk_api.h" \
        "${target_dir}/lib/libvosk.so"; then
        echo "Ready: Vosk"
        return
    fi

    if ! all_files_exist \
        "${source_dir}/include/vosk_api.h" \
        "${source_dir}/lib/libvosk.so"; then
        report_missing "Vosk" \
            "git clone https://github.com/alphacep/vosk-api.git third_party_build/vosk/vosk-api && ./third_party_build/vosk/build.sh"
        return
    fi

    echo "Staging Vosk..."
    mkdir -p -- "${target_dir}/include" "${target_dir}/lib"
    cp -a -- "${source_dir}/include/vosk_api.h" "${target_dir}/include/"
    cp -a -- "${source_dir}/lib/libvosk.so" "${target_dir}/lib/"
}

mkdir -p -- "${voicecore_third_party}"

stage_onnxruntime
stage_onnxruntime_extensions
stage_sherpa_onnx
stage_vosk

if (( missing_dependencies != 0 )); then
    echo "Third-party dependencies are not ready; build stopped." >&2
    exit 1
fi

echo "All VoiceCore third-party dependencies are ready."
