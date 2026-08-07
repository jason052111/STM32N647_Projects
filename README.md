# STM32N647 Projects

Standalone command-line build repository for STM32N647 projects.

This repository builds selected STM32N647 projects from the command line
without opening STM32CubeIDE. Project sources, BSP files, linker scripts,
startup code, STM32Cube firmware drivers, and required middleware files are
kept in this repository so the build does not depend on a local IDE workspace
path.

## Supported Environment

The current build flow is tested on WSL/Linux with GNU Make and the Arm
embedded GCC toolchain.

## Install Toolchain

On Ubuntu/WSL:

```bash
sudo apt update
sudo apt install make git gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi
```

Check the tools:

```bash
arm-none-eabi-gcc --version
arm-none-eabi-objcopy --version
arm-none-eabi-size --version
make --version
```

The build expects these commands to be available in `PATH`:

```text
arm-none-eabi-gcc
arm-none-eabi-objcopy
arm-none-eabi-size
make
```

## STM32 Signing Tool

The `991_AI_People_Detection` FSBL build needs `STM32_SigningTool_CLI`.
This tool is installed with STM32CubeProgrammer or STM32CubeIDE.

If `STM32_SigningTool_CLI` is already in `PATH`, no extra option is needed.
Otherwise pass the tool path through `STM32_SIGNING_TOOL`:

```bash
make PROJECT=991_AI_People_Detection \
  STM32_SIGNING_TOOL=/mnt/c/ST/STM32CubeIDE_2.0.0/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.300.202508131133/tools/bin/STM32_SigningTool_CLI.exe
```

## Supported Projects

```text
01_LED
991_AI_People_Detection
```

The default project is `01_LED`.

## Build 01_LED

From the repository root:

```bash
make
```

This is equivalent to:

```bash
make PROJECT=01_LED
```

Clean only the `01_LED` build:

```bash
make PROJECT=01_LED clean
```

Expected outputs:

```text
build/01_LED/01_LED_Appli.elf
build/01_LED/01_LED_Appli.bin
build/01_LED/01_LED_Appli.map
build/01_LED/appli.hex
```

## Build 991 AI People Detection

Build both FSBL and Appli:

```bash
make PROJECT=991_AI_People_Detection \
  STM32_SIGNING_TOOL=/path/to/STM32_SigningTool_CLI
```

Build with parallel jobs:

```bash
make PROJECT=991_AI_People_Detection \
  STM32_SIGNING_TOOL=/path/to/STM32_SigningTool_CLI \
  -j$(nproc)
```

Build only FSBL:

```bash
make PROJECT=991_AI_People_Detection fsbl \
  STM32_SIGNING_TOOL=/path/to/STM32_SigningTool_CLI
```

Build only Appli:

```bash
make PROJECT=991_AI_People_Detection appli -j$(nproc)
```

Clean only the `991_AI_People_Detection` build:

```bash
make PROJECT=991_AI_People_Detection clean
```

Expected FSBL outputs:

```text
build/991_AI_People_Detection/FSBL/991_AI_People_Detection_FSBL.elf
build/991_AI_People_Detection/FSBL/991_AI_People_Detection_FSBL.bin
build/991_AI_People_Detection/FSBL/991_AI_People_Detection_FSBL-trusted.bin
build/991_AI_People_Detection/FSBL/fsbl.hex
```

Expected Appli outputs:

```text
build/991_AI_People_Detection/Appli/991_AI_People_Detection_Appli.elf
build/991_AI_People_Detection/Appli/991_AI_People_Detection_Appli.bin
build/991_AI_People_Detection/Appli/991_AI_People_Detection_Appli.map
build/991_AI_People_Detection/Appli/appli.hex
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
|-- Drivers/
|   `-- BSP/
|-- Middlewares/
|-- STM32Cube_FW_N6_V1.0.0/
`-- build/
```

## Notes

- Top-level `Makefile` selects the project with `PROJECT`.
- Each `configs/*.mk` file contains compiler flags, include paths, source
  files, linker scripts, libraries, and output rules for one project.
- STM32CubeIDE metadata such as `.project`, `.cproject`, `.mxproject`, and
  `.launch` is not required for this command-line build flow.
- Build outputs are ignored by Git through `.gitignore`.
- The `991_AI_People_Detection` Appli build uses the Release-style flags
  `-Os`, `-g0`, and `-DNDEBUG`.

## Troubleshooting

If `arm-none-eabi-gcc` is not found, install the toolchain or add it to `PATH`.

If `nano.specs` or `nosys.specs` is not found, install:

```bash
sudo apt install libnewlib-arm-none-eabi
```

If the compiler does not recognize `-mcpu=cortex-m55`, use a newer Arm embedded
GCC toolchain.

If `STM32_SigningTool_CLI` is not found, pass the full path with
`STM32_SIGNING_TOOL=/path/to/STM32_SigningTool_CLI`.
