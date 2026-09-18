#!/bin/bash

set -eu

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

STEDGEAI_BIN="${STEDGEAI:-stedgeai}"
OUTPUT_DIR="st_ai_output_centerface"
WORKSPACE_DIR="st_ai_ws_centerface"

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
  --workspace "$WORKSPACE_DIR" \
  --output "$OUTPUT_DIR"

cp "$OUTPUT_DIR/fd_ecblobs.h" .
cp "$OUTPUT_DIR/fd.c" .
cp "$OUTPUT_DIR/fd.h" .
cp "$OUTPUT_DIR/fd_atonbuf.xSPI2.raw" fd_data.xSPI2.bin

arm-none-eabi-objcopy \
  -I binary fd_data.xSPI2.bin \
  --change-addresses 0x70200000 \
  -O ihex ../Binary/network-data.hex
