# Vosk Builder (Linux x86_64)

This folder compiles the latest `libvosk.so` from your local cloned `vosk-api` repository together with the optimized `kaldi` backend.

## Structure
- `vosk-api/` (Your cloned repository)
- `Dockerfile` (Builds OpenBLAS, OpenFST, Kaldi, and compiles `libvosk.so`)
- `build.sh` (Helper script to run Docker build & export artifacts)

## Usage

### Run the build script
```bash
chmod +x third_party_build/vosk/build.sh
./third_party_build/vosk/build.sh
```

### Or run Docker commands manually
```bash
# 1. Build the Docker image
docker build -t vosk-builder -f third_party_build/vosk/Dockerfile third_party_build/vosk

# 2. Extract artifacts to output/
mkdir -p third_party_build/vosk/output
docker run --rm -v "$(pwd)/third_party_build/vosk/output:/output" vosk-builder

# 3. Verify the generated library
ls -la third_party_build/vosk/output/lib/
```
