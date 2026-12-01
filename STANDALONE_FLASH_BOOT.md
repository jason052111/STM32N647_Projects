# Standalone XSPI2 boot (STM32N657)

This port follows the `991_AI_People_Detection` boot layout while using the
hardware settings validated on the current STM32N657 board.

## Memory layout

| Image | CPU address | Physical flash offset | Purpose |
| --- | ---: | ---: | --- |
| `fsbl.hex` | `0x70000000` | `0x00000000` | Signed N657 FSBL |
| `appli.hex` | `0x70100400` | `0x00100400` | ThreadX XIP application |
| `network-data.hex` | `0x70200000` | `0x00200000` | CenterFace weights |
| `faceid-data.hex` | `0x70D00000` | `0x00D00000` | FaceID weights |

The Release application reads CenterFace and FaceID weights directly from
XSPI2. It does not copy them to PSRAM. PSRAM `0x90000000-0x913FFFFF` is
reserved for AI work buffers, and the LCD/camera buffer begins at
`0x91400000`.

## Build

Select the `Release` CMake preset and build `all`. A successful build creates:

```text
Binary/fsbl.hex
Binary/appli.hex
Binary/network-data.hex
Binary/faceid-data.hex
Binary/MX66U1G45G_N657_Custom.stldr
```

`Debug` loads the application into internal RAM, but the generated 991 models
still read their weights from NOR at `0x70200000` and `0x70D00000`. Program the
model images once before using the Application Debug launch configuration.

## Validate the installed external loader

Run this first. It only reads 16 bytes and does not erase or program Flash:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\test-external-loader.ps1
```

The selected loader is built with this project and reuses the same verified
N657 XSPI2/GPION and MX66 driver as the application. The stock
`MX66UW1G45G_STM32N6570-DK.stldr` does not initialize this custom board.

## Program and boot

After the loader read test and Release build both pass:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\program-standalone.ps1
```

Both CenterFace and FaceID weights are programmed by default because the 991
pipeline runs FaceID for every accepted face. The script verifies each image
and programs FSBL last. For a deliberate CenterFace-only diagnostic install,
pass `-IncludeFaceId:$false`.

After reset, FSBL initializes and maps APS256 PSRAM on XSPI1 and MX66 NOR on
XSPI2, then jumps to the XIP application at `0x70100400`.

