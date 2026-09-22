#!/bin/bash

set -eu

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

STEDGEAI_BIN="${STEDGEAI:-stedgeai}"

FD_OUTPUT_DIR="st_ai_output_centerface"
FD_WORKSPACE_DIR="st_ai_ws_centerface"

FACEID_OUTPUT_DIR="st_ai_output_faceid"
FACEID_WORKSPACE_DIR="st_ai_ws_faceid"

# Model 1: CenterFace
"$STEDGEAI_BIN" generate \
  --name fd \
  --c-api legacy \
  --no-inputs-allocation \
  --no-outputs-allocation \
  --model centerface.tflite \
  --target stm32n6 \
  --st-neural-art default@user_neuralart.json \
  --input-data-type uint8 \
  --output-data-type float32 \
  --workspace "$FD_WORKSPACE_DIR" \
  --output "$FD_OUTPUT_DIR"

cp "$FD_OUTPUT_DIR/fd_ecblobs.h" .
cp "$FD_OUTPUT_DIR/fd.c" .
cp "$FD_OUTPUT_DIR/fd.h" .
cp "$FD_OUTPUT_DIR/fd_atonbuf.xSPI2.raw" fd_data.xSPI2.bin

arm-none-eabi-objcopy \
  -I binary fd_data.xSPI2.bin \
  --change-addresses 0x70200000 \
  -O ihex ../Binary/network-data.hex

# Model 2: MobileFaceNet
"$STEDGEAI_BIN" generate \
  --name faceid \
  --c-api legacy \
  --no-inputs-allocation \
  --no-outputs-allocation \
  --model mobilefacenet_int8_faces.onnx \
  --target stm32n6 \
  --st-neural-art faceid@user_neuralart.json \
  --input-data-type uint8 \
  --output-data-type float32 \
  --workspace "$FACEID_WORKSPACE_DIR" \
  --output "$FACEID_OUTPUT_DIR"

cp "$FACEID_OUTPUT_DIR/faceid_ecblobs.h" .
cp "$FACEID_OUTPUT_DIR/faceid.c" .
cp "$FACEID_OUTPUT_DIR/faceid.h" .
cp "$FACEID_OUTPUT_DIR/faceid_atonbuf.xSPI2.raw" faceid_data.xSPI2.bin

arm-none-eabi-objcopy \
  -I binary faceid_data.xSPI2.bin \
  --change-addresses 0x70D00000 \
  -O ihex ../Binary/faceid-data.hex
