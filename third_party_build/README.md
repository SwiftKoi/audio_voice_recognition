# Third-party dependencies

This directory contains reproducible recipes for preparing the native
dependencies used by VoiceCore. Build outputs, downloaded archives, extracted
packages, and cloned upstream repositories are intentionally excluded from Git.

All commands below are run from the repository root. Individual download/build
scripts prepare dependencies in this directory. The normal repository
`build.sh` then runs `third_party_build/prepare.sh` to stage those artifacts
into `VoiceCore/third_party/` before Docker or CMake starts.

If an artifact is absent from both locations, staging exits with the exact
command needed to prepare it.

## ONNX Runtime 1.28.1

ONNX Runtime uses Microsoft's official prebuilt Linux x64 archive:

```bash
./third_party_build/onnxruntime/download.sh
```

The archive is extracted to:

```text
third_party_build/onnxruntime/onnxruntime-linux-x64-1.28.1/
```

It is staged into `VoiceCore/third_party/onnxruntime/`.

## ONNX Runtime Extensions

ONNX Runtime Extensions is built from source because the project does not
publish the required standalone Linux shared-library package:

```bash
./third_party_build/onnxruntime_extensions/build.sh
```

Artifacts are written to `third_party_build/onnxruntime_extensions/output/`.
They are staged into `VoiceCore/third_party/onnxruntime-extensions/`.

## Vosk

Vosk and its Kaldi dependencies are built from current source:

```bash
git clone https://github.com/alphacep/vosk-api.git third_party_build/vosk/vosk-api
./third_party_build/vosk/build.sh
```

Artifacts are written to `third_party_build/vosk/output/`.
They are staged into `VoiceCore/third_party/vosk-linux-x64/`.

## sherpa-onnx

The sherpa-onnx C API is built from its pinned source tag in Docker:

```bash
./third_party_build/sherpa_onnx/build.sh
```

Artifacts are written to `third_party_build/sherpa_onnx/output/`.
They are staged into `VoiceCore/third_party/sherpa-onnx-linux-x64/`.

## Manual staging

`build.sh` runs staging automatically. To run only this step:

```bash
./third_party_build/prepare.sh
```

## Version-control policy

Commit:

- `README.md` documentation
- `Dockerfile` build recipes
- `*.sh` helper scripts

Do not commit:

- `output/` directories
- cloned upstream repositories such as `vosk-api/`
- downloaded archives
- extracted binary packages
- generated libraries, headers, or build trees
