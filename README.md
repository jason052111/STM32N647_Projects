# STM32N647 Edge AI Projects

這個 repository 是我在 STM32N647 上進行 Edge AI、camera 與 RTOS 整合的開發環境。我希望整個專案不依賴 STM32CubeIDE 的 workspace 或電腦上的絕對路徑，而是可以在 WSL/Linux 中使用指令完成模型轉換、韌體編譯與版本控制。

目前主要專案是 `991_AI_People_Detection`。它原本執行 Tiny YOLOv2 people detection，目前已移植為使用 **CenterFace** 的即時人臉偵測系統，並已在 STM32N647 開發板上測試成功。

## 我的目標

我的最終目標是在 STM32N647 上完成一套即時人臉辨識系統：

1. 在板子上用 camera 擷取影像。
2. 使用 NPU 執行 face detection，找出人臉與五個 facial landmarks。
3. 根據 landmarks 完成人臉對齊。
4. 使用 MobileFaceNet 將人臉轉成 embedding。
5. 在板子的 local gallery 中用 cosine similarity 辨識身分。
6. 將 enrollment、完整 gallery 與 unknown 紀錄交由後端 database 管理。
7. 讓多塊板子從後端同步 gallery，在不同裝置上辨識相同的人。

## 目前完成的內容

- 建立不依賴 STM32CubeIDE 的 GNU Make command-line build 流程。
- 可在 WSL/Linux 使用 `arm-none-eabi-gcc` 編譯 FSBL 與 Appli。
- 將 AI runtime 升級到 ST Edge AI 4.0.0 使用的 STM32CubeAI 12 runtime。
- 使用 ST Edge AI 將 `centerface.tflite` 轉成 STM32N6 NPU 可執行的程式與 weights。
- 將 CenterFace input 設定為 `uint8 [1, 3, 128, 128]`。
- 將 camera 的 BGR/HWC 畫面轉換成模型需要的 RGB/CHW 格式。
- 在 NPU 上執行 CenterFace inference。
- 處理 CenterFace 的四個 float32 outputs：scale、landmarks、heatmap 與 offset。
- 實作 confidence filtering、bounding-box decoding 與 NMS。
- 取得人臉 bounding box 與五個 facial landmarks。
- 使用 ThreadX 分別管理 camera/ISP、AI inference、postprocess 與 display 流程。
- 已在實體 STM32N647 開發板上完成 build、燒錄與人臉偵測測試。

目前完成的是 **face detection**，還不是完整的 face recognition。MobileFaceNet、face embedding、local gallery 與後端同步是後續階段。

## 目前的資料流程

```text
IMX335 camera
    -> DCMIPP resize / RGB888 output (128 x 128)
    -> CPU cache synchronization
    -> BGR/HWC to RGB/CHW conversion
    -> CenterFace on STM32N6 NPU
    -> scale / landmarks / heatmap / offset
    -> CenterFace decode and NMS
    -> face bounding boxes and five landmarks
    -> LCD display
```

## 支援的專案

```text
01_LED
991_AI_People_Detection
```

Top-level `Makefile` 預設選擇 `01_LED`，可以用 `PROJECT` 指定其他專案。

## 環境需求

### Hardware

- STM32N647 開發板
- IMX335 camera module
- ST-LINK 或板載 debugger/programmer
- 板卡使用的 external flash loader：`MX25UM25645G_ATK-CNN647B_ExtMemLoader.stldr`

### Software

- Windows 及 WSL2，或原生 Ubuntu/Linux
- GNU Make
- Arm GNU Toolchain (`arm-none-eabi-gcc`、`objcopy`、`size`)
- Git
- ST Edge AI Core 4.0.0
- STM32CubeProgrammer 或包含 Signing Tool 的 STM32CubeIDE
- `STM32_SigningTool_CLI`，用來產生 trusted FSBL image

目前驗證過的主要版本：

```text
GNU Make                         4.3
arm-none-eabi-gcc                13.2.1
GNU objcopy                      2.42
ST Edge AI Core                  4.0.0
STM32CubeAI                      12.0.0
STM32 Signing Tool              2.21.0
```

## Fresh Clone 後的完整流程

### 1. Clone repository

```bash
git clone https://github.com/jason052111/STM32N647_Projects.git
cd STM32N647_Projects
```

### 2. 安裝 WSL/Linux build tools

在 Ubuntu/WSL 執行：

```bash
sudo apt update
sudo apt install make git gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi
```

確認工具：

```bash
arm-none-eabi-gcc --version
arm-none-eabi-objcopy --version
arm-none-eabi-size --version
make --version
```

### 3. 設定 ST tools 路徑

以下是目前電腦上的範例路徑，其他電腦需要改成實際安裝位置：

```bash
export STEDGEAI="/mnt/c/ST/STEdgeAI/4.0/Utilities/windows/stedgeai.exe"

export STM32_SIGNING_TOOL="/mnt/c/ST/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.300.202508131133/tools/bin/STM32_SigningTool_CLI.exe"
```

確認 ST Edge AI：

```bash
"$STEDGEAI" --version
```

### 4. 產生 CenterFace NPU model

`network-data.hex` 和其他 build outputs 不會放進 Git，因此 fresh clone 後需要先執行模型產生腳本：

```bash
bash Projects/99_Applications/991_AI_People_Detection/Model/generate-n6-model.sh
```

腳本會使用：

```text
Projects/99_Applications/991_AI_People_Detection/Model/centerface.tflite
```

並產生：

```text
Model/fd.c
Model/fd.h
Model/fd_ecblobs.h
Model/fd_data.xSPI2.bin
Binary/network-data.hex
```

模型 weights 會被放到 `0x70200000`。`st_ai_output_centerface/` 與 `st_ai_ws_centerface/` 是暫存目錄，不會提交到 Git。

### 5. Build FSBL 與 Appli

完整 build：

```bash
make PROJECT=991_AI_People_Detection -j$(nproc)
```

如果沒有先 export Signing Tool，也可以直接指定：

```bash
make PROJECT=991_AI_People_Detection \
  STM32_SIGNING_TOOL=/path/to/STM32_SigningTool_CLI \
  -j$(nproc)
```

分開 build：

```bash
make PROJECT=991_AI_People_Detection fsbl \
  STM32_SIGNING_TOOL="$STM32_SIGNING_TOOL"

make PROJECT=991_AI_People_Detection appli -j$(nproc)
```

清除 build directory：

```bash
make PROJECT=991_AI_People_Detection clean
```

### 6. Build outputs

FSBL：

```text
build/991_AI_People_Detection/FSBL/991_AI_People_Detection_FSBL.elf
build/991_AI_People_Detection/FSBL/991_AI_People_Detection_FSBL.bin
build/991_AI_People_Detection/FSBL/991_AI_People_Detection_FSBL-trusted.bin
build/991_AI_People_Detection/FSBL/fsbl.hex
```

Application：

```text
build/991_AI_People_Detection/Appli/991_AI_People_Detection_Appli.elf
build/991_AI_People_Detection/Appli/991_AI_People_Detection_Appli.bin
build/991_AI_People_Detection/Appli/991_AI_People_Detection_Appli.map
build/991_AI_People_Detection/Appli/appli.hex
```

Model weights：

```text
Projects/99_Applications/991_AI_People_Detection/Binary/network-data.hex
```

### 7. 燒錄與執行

使用 STM32CubeProgrammer，載入板卡對應的 external loader，然後燒錄以下三個 Intel HEX images：

| Image | 位址 | 用途 |
| --- | --- | --- |
| `fsbl.hex` | `0x70000000` | 初始化 external memories 並啟動 application |
| `appli.hex` | `0x70100400` | ThreadX、camera、NPU 與 display application |
| `network-data.hex` | `0x70200000` | CenterFace NPU weights |

這些位址已經寫入對應的 HEX 檔案。完成燒錄並重新啟動板子後，camera 畫面會顯示在 LCD 上；偵測到人臉時會顯示 `face` bounding box。

FSBL 必須使用 Signing Tool 的 `-align` 選項產生。本 repository 的 Makefile 已包含這個設定。

## Build 01_LED

`01_LED` 是預設專案：

```bash
make
```

也可以明確指定：

```bash
make PROJECT=01_LED
make PROJECT=01_LED clean
```

## Repository Layout

```text
.
|-- Makefile
|-- configs/
|   |-- 01_LED.mk
|   |-- 991_AI_People_Detection.mk
|   |-- 991_AI_People_Detection_fsbl_sources.mk
|   `-- 991_AI_People_Detection_appli_sources.mk
|-- Projects/
|   |-- 01_LED/
|   `-- 99_Applications/
|       `-- 991_AI_People_Detection/
|           |-- Appli/
|           |-- FSBL/
|           |-- Model/
|           `-- Binary/
|-- Drivers/
|-- Middlewares/
|-- STM32Cube_FW_N6_V1.0.0/
`-- build/
```

## 未來規劃

接下來我預計依序完成：

1. 使用 CenterFace landmarks 進行 face alignment。
2. 將 MobileFaceNet 轉換並部署到 STM32N647 NPU。
3. 產生 128-dimensional face embedding。
4. 建立 local gallery，使用 cosine similarity 輸出姓名或 `unknown`。
5. 支援 enrollment，將多張樣本整合成穩定的 identity template。
6. 將 local gallery 儲存在 external NOR flash，重新開機後仍可辨識。
7. 建立後端 identity database 與 gallery version 管理。
8. 只在 unknown track 穩定且符合條件時非同步上傳，避免每一幀重複傳送。
9. 讓多塊 STM32N647 板子同步相同 gallery。

最終系統會優先在板子本地即時辨識。後端負責 enrollment、完整資料管理與多裝置同步，不會讓每一幀辨識都依賴網路連線。

## 注意事項

- `.project`、`.cproject`、`.mxproject` 與 `.launch` 不參與 command-line build。
- `build/`、`*.elf`、`*.bin`、`*.hex`、`*.map`、`*.o` 與 `*.d` 不會提交到 Git。
- `fd.c`、`fd.h` 與 `fd_ecblobs.h` 是 ST Edge AI 產生且 firmware build 所需的檔案。
- 更換模型後不能只替換 model file；還必須確認 input shape、資料格式、output 順序、buffer 大小與 postprocess 是否一致。
- CenterFace 目前的四個 output 順序是 scale、landmarks、heatmap、offset。

## Troubleshooting

找不到 Arm compiler：

```bash
sudo apt install gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi
```

找不到 ST Edge AI：

```bash
export STEDGEAI=/path/to/stedgeai.exe
"$STEDGEAI" --version
```

找不到 Signing Tool：

```bash
make PROJECT=991_AI_People_Detection fsbl \
  STM32_SIGNING_TOOL=/path/to/STM32_SigningTool_CLI
```

如果重新執行模型轉換後出現 LL_ATON version mismatch，需要確認 ST Edge AI 產生器與 repository 中的 STM32N6 AI middleware/runtime 版本相容。
