# 991 AI People Detection port for the custom STM32N657 board

This folder ports the application flow from
`Projects/99_Applications/991_AI_People_Detection` to the current custom
STM32N657 board. It keeps the board-level XSPI, PSRAM, RGB LCD, IMX335 and FSBL
settings already validated by project 004, while restoring the 991 software
architecture:

- ThreadX application with separate camera, inference, post-process, display
  and ISP work
- DCMIPP Pipe 1 for the live RGB565 LCD image
- DCMIPP Pipe 2 for the AI input image
- CenterFace detection and the original 991 post-processing
- FaceID embedding and face gallery flow
- Red detection boxes on the LTDC foreground layer
- XIP application, CenterFace weights and FaceID weights in XSPI2 NOR
- Camera/LCD/AI work buffers in XSPI1 PSRAM
- USB CDC guest-profile export to a Windows PC through CN18

The original project 004 is not modified.

## Build

Open this folder in VS Code and select the `Release` CMake preset for the
standalone image. Build `all`. The important outputs are:

```text
Binary/fsbl.hex
Binary/appli.hex
Binary/network-data.hex
Binary/faceid-data.hex
Binary/MX66U1G45G_N657_Custom.stldr
```

Use the `Debug` preset only after the two model images have already been
programmed in NOR. Debug loads the application itself into internal RAM; it
does not copy the generated Flash models to PSRAM.

Debug and Release use separate application build directories:
`Appli/build/Debug` and `Appli/build/Release`.

## Program and boot

Read-only external-loader check:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\test-external-loader.ps1
```

Program and verify the application, both models and FSBL:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\program-standalone.ps1
```

The script programs FSBL last so an interrupted operation does not boot an
incomplete image. Use the same BOOT switch position that passed the standalone
power-on test in project 004.

## Name and deploy a registered guest

After USER1 enrollment reaches `GUEST READY`, connect the USB CDC port and run:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\pc-guest.ps1
```

Press TAMP once when the script starts listening. After all three face templates
arrive, enter the person's English name. The script archives the raw profile and
generated include under `Capture`, then updates:

```text
Appli/Core/Src/face_gallery_generated.inc
```

The generated gallery contains biometric data and is intentionally ignored by
Git. If this file is absent, the application builds with an empty static
gallery; on-device guest enrollment still works normally.

To receive, name and build a Debug application in one run:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\pc-guest.ps1 -Build -BuildPreset Debug
```

To receive, name, build a Release application and program only the application
image back to the board:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\pc-guest.ps1 -Program
```

Pass `-Name "Jason"` to skip the interactive name prompt. The generated gallery
contains the front, left and right templates under the same name. Installing a
new guest profile replaces the currently generated static gallery.

See `PORTING_STATUS.md` for the exact memory map, Watch variables and the first
hardware validation checklist.

`UVC_PC_STREAMING.md` documents the earlier PC video experiment. That path is
not enabled in the current CDC guest-export build.
