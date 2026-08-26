# ONNX Runtime Extensions Builder (Linux x86_64)

This folder builds `libortextensions.so` for Linux inside Docker.

## Usage

### Run the build script
```bash
chmod +x third_party_build/onnxruntime_extensions/build.sh
./third_party_build/onnxruntime_extensions/build.sh
```

### Or run Docker manually:
```bash
# 1. Build the Docker image
docker build -t ort-extensions-builder -f third_party_build/onnxruntime_extensions/Dockerfile third_party_build/onnxruntime_extensions

# 2. Extract artifacts to output/
mkdir -p third_party_build/onnxruntime_extensions/output
docker run --rm -v "$(pwd)/third_party_build/onnxruntime_extensions/output:/output" ort-extensions-builder
```
