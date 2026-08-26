# ONNX Runtime downloader (Linux x86_64)

This directory downloads and extracts the official ONNX Runtime `1.28.1`
Linux x64 package.

Run from the repository root:

```bash
./third_party_build/onnxruntime/download.sh
```

The extracted package is placed at:

```text
third_party_build/onnxruntime/onnxruntime-linux-x64-1.28.1/
```

Running the script again leaves an existing complete package unchanged. An
existing but incomplete target directory is reported as an error instead of
being overwritten.

