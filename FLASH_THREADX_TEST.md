# Project 004 validation notes

The standalone ThreadX, NOR, PSRAM, camera and NPU experiments from project
004 were used as board-level evidence for this port. Their old model-staging
workflow is not active in this project.

This project follows the 991 layout instead:

- application executes from XSPI2 NOR
- CenterFace weights remain at `0x70200000`
- FaceID weights remain at `0x70D00000`
- PSRAM is reserved for LCD, camera and AI work buffers

Use `PORTING_STATUS.md` for the current validation procedure and Watch
variables.
