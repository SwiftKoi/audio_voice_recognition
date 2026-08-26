# Sherpa-ONNX & ONNX Runtime Builder (Linux x86_64)

This builder compiles `libsherpa-onnx-c-api.so` (tag `v1.13.6`) and extracts matching `libonnxruntime.so` into a local `output/` directory.

## Usage

### Run the build script
```bash
chmod +x third_party_build/sherpa_onnx/build.sh
./third_party_build/sherpa_onnx/build.sh
```

### Or run Docker manually
```bash
# 1. Build the Docker image
docker build -t sherpa-onnx-builder -f third_party_build/sherpa_onnx/Dockerfile third_party_build/sherpa_onnx

# 2. Extract artifacts into output/
mkdir -p third_party_build/sherpa_onnx/output
docker run --rm -v "$(pwd)/third_party_build/sherpa_onnx/output:/output" sherpa-onnx-builder
```
