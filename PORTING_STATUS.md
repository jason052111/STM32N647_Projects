# Porting status and board validation

## Current status

The 991 application is integrated with the custom STM32N657 board support.
The camera, LCD, AI inference, FaceID, standalone boot flow and USB CDC guest
export have been validated on the board. Debug and Release application builds
are supported.

The current port uses:

- the custom board XSPI1 APS256 PSRAM settings from project 004
- the custom board XSPI2 MX66 NOR settings and external loader from project 004
- the custom RGB LCD bootstrap from project 004
- the IMX335 CSI, DCMIPP and bit-banged PD4/PD14 control bus settings
- the original 991 ThreadX camera, AI, post-process, display and FaceID flow
- USB1 HS CDC output of the three guest templates through CN18

## Flash memory map

| Image | CPU address | Flash offset |
| --- | ---: | ---: |
| FSBL | `0x70000000` | `0x00000000` |
| Application | `0x70100400` | `0x00100400` |
| CenterFace weights | `0x70200000` | `0x00200000` |
| FaceID weights | `0x70D00000` | `0x00D00000` |

The Release application reads both weight files directly from NOR. They are
not copied to PSRAM. PSRAM is used for LCD, camera and AI working buffers.

## First board test

1. Build the `Release` preset.
2. Run `Tools/test-external-loader.ps1`. This is a read-only loader test.
3. Run `Tools/program-standalone.ps1`. It programs and verifies the
   application, both models and FSBL.
4. Put the BOOT switches in the same standalone position used by the successful
   project 004 power-on test, disconnect the debugger and power-cycle the board.
5. Confirm that the live camera image continuously updates on the LCD.
6. Present a face and confirm that a red box follows the face.
7. Hold the board's middle `USER1` button for at least two seconds and release
   it to start FaceID enrollment. Follow the LCD prompts to collect the front,
   left and right templates. USER1 is connected to PC13 with an external
   10 kOhm pull-down.
8. Connect the USB-C data port to the PC, run `Tools/pc-guest.ps1`, and
   short-press TAMP to export and name the completed guest profile.

## Debug Watch variables

Add these variables to Watch when diagnosing the first run:

| Variable | Expected value or behavior |
| --- | --- |
| `g_991_port_state` | `3` after board and LCD bootstrap |
| `g_991_app_state` | `4` after all 991 threads are created |
| `g_991_display_frame_count` | continuously increasing |
| `g_991_nn_frame_count` | continuously increasing |
| `g_991_inference_count` | continuously increasing |
| `g_991_inference_ms` | non-zero and reasonably stable |
| `g_991_detection_count` | `0` without a face, positive with a detected face |
| `g_991_user1_button_state` | `0` released, `1` while USER1 is pressed |
| `g_991_enroll_state` | `0` idle, `1` collecting, `2` complete, negative on failure |
| `g_991_enroll_sample_count` | advances from `0` to `30` during enrollment |
| `g_991_enroll_embedding` | 128 normalized floats after enrollment completes |
| `g_991_camera_init_status` | `0` |
| `g_991_camera_display_pipe_status` | `0` |
| `g_991_camera_nn_pipe_status` | `0` |
| `g_991_camera_display_start_status` | `0` |
| `g_991_camera_nn_start_status` | `0` |
| `g_991_guest_valid` | `1` after all three guest templates are ready |
| `g_991_guest_export_state` | `2` after a successful TAMP export |
| `g_991_usb_cdc_state` | `2` after the PC configures the CDC device |

Negative `g_991_app_state` values identify the first camera failure:

| Value | Meaning |
| ---: | --- |
| `-3` | camera or DCMIPP pipe configuration failed |
| `-4` | display capture pipe failed to start |
| `-5` | NN buffer allocation or NN capture pipe start failed |

## Known build warnings

The current build still reports legacy project-004 validation helpers as
unused, a duplicate `USE_HAL_DRIVER` definition in the ST NPU cache source and
an RWX load-segment linker warning. These warnings do not stop image creation.
They are cleanup work, not blockers for the first hardware validation.

`UVC_PC_STREAMING.md` is retained as an experimental record. UVC video is not
part of the current CDC guest-export build.
