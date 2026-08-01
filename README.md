# STM32N647 Projects

Standalone command-line build repository for STM32N647 projects.

This repository is intended to build projects from the command line without
opening STM32CubeIDE. The required project sources, BSP files, linker scripts,
startup code, and STM32Cube firmware driver files are kept inside this
repository so the build does not depend on a local IDE workspace path.

## Supported Environment

The current build flow is tested for WSL/Linux with GNU Make and the Arm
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
make --version
```

The build expects these commands to be available in `PATH`:

```text
arm-none-eabi-gcc
arm-none-eabi-objcopy
arm-none-eabi-size
make
```

## Build

From the repository root:

```bash
make
```

The default project is `01_LED`. This is equivalent to:

```bash
make PROJECT=01_LED
```

## Clean

```bash
make clean
```

## Build Outputs

The `01_LED` build outputs are generated under:

```text
build/01_LED/
```

Expected output files:

```text
01_LED_Appli.elf
01_LED_Appli.bin
01_LED_Appli.map
appli.hex
```

Build outputs are ignored by Git through `.gitignore`.

## Repository Layout

```text
.
|-- Makefile
|-- configs/
|   `-- 01_LED.mk
|-- Projects/
|   `-- 01_LED/
|-- Drivers/
|   `-- BSP/
|-- STM32Cube_FW_N6_V1.0.0/
|   `-- Drivers/
`-- build/
```

## Notes

- `configs/01_LED.mk` contains the compiler flags, include paths, source files,
  linker script, and output rules for the `01_LED` project.
- STM32CubeIDE project metadata such as `.project` and `.cproject` is not
  required for this command-line build flow.
- The current `01_LED` build uses the linker script:

```text
Projects/01_LED/STM32CubeIDE/Appli/STM32N647X0HXQ_ROMxspi2_RAMxspi1.ld
```

## Troubleshooting

If `arm-none-eabi-gcc` is not found, install the toolchain or add it to `PATH`.

If `nano.specs` or `nosys.specs` is not found, install:

```bash
sudo apt install libnewlib-arm-none-eabi
```

If the compiler does not recognize `-mcpu=cortex-m55`, use a newer Arm embedded
GCC toolchain.
