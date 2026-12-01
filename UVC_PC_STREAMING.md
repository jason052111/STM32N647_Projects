# USB UVC camera streaming

> Experimental archive: this path is not enabled in the current application
> build. The validated USB function is CDC guest-profile export.

The application exposes the custom STM32N657 board as an H.264 USB camera.
It sends the clean 800 x 480 RGB565 camera image at 5 frames per second. The
LCD overlay remains local to the board and is not included in the PC video.

The camera, LCD and AI pipelines keep running when USB is disconnected. The PC
opens the UVC stream first, then a short USER1 press starts one capture window.
The board streams for about 31 seconds so a 30-second PC recording can close
cleanly without buffering the complete video in MCU memory.

The capture baseline uses independent IDR frames. At 5 FPS this keeps USB load
bounded and lets the PC recover immediately after a damaged packet without
depending on an earlier P-frame. The rate can be raised after transport is
validated on the target board and cable.

## Connect the board

1. Program the complete Release image with `Tools/program-standalone.ps1`.
2. Use a data-capable USB cable between board connector CN18 and the PC.
   A USB-A to USB-C cable or USB-C to USB-C cable is valid when it carries data.
3. Power-cycle the board and wait for the live LCD image.
4. Open Windows Device Manager. `STM32 uvc` should appear under Cameras.

The USB-C connector can carry power and USB data at the same time. A
charge-only cable powers the board but will not create a camera device on the
PC.

## Quick Windows test

Open the Windows Camera application and switch cameras until `STM32 uvc` is
selected. This is the simplest reception test and does not require FFmpeg.

## FFmpeg tools

Install FFmpeg once on the PC:

```powershell
winget install --id Gyan.FFmpeg -e
```

Open a new PowerShell window after installation. From this project folder,
list all camera devices:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\pc-uvc.ps1 -Mode list
```

Preview the board video:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\pc-uvc.ps1 -Mode preview
```

After the preview window opens, short-press USER1. The board sends about 30
seconds of video. The preview remains open and waits for the next short press.

Record 30 seconds to an MP4 file. Start this command first, then short-press
USER1 once:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\pc-uvc.ps1 -Mode record -DurationSeconds 30
```

Capture five seconds of undecoded H.264 for transport diagnostics:

```powershell
powershell -ExecutionPolicy Bypass -File .\Tools\pc-uvc.ps1 -Mode diagnose -DurationSeconds 5
```

Recordings are written to `Capture` by default. A different output path can be
selected with `-OutputPath`.

## Debug Watch variables

| Variable | Expected value or behavior |
| --- | --- |
| `g_991_uvc_state` | `4` while waiting for the PC, `5` while streaming |
| `g_991_uvc_stream_active` | `1` after the PC opens the camera |
| `g_991_uvc_frame_count` | increases during each USER1 capture window |
| `g_991_uvc_drop_count` | may increase if the PC is not consuming frames fast enough |
| `g_991_uvc_encode_error_count` | remains `0` |
| `g_991_uvc_last_frame_size` | non-zero encoded H.264 frame size |
| `g_991_uvc_last_encode_ms` | non-zero encoder time in milliseconds |
| `g_991_uvc_first_frame_nal_mask` | normally `0x1A0` or another value containing bits `0x1A0` |
| `g_991_uvc_last_intra_nal_mask` | contains `0x1A0` for IDR, SPS and PPS |
| `g_991_uvc_header_retry_count` | remains `0`, or increases briefly before a valid recovery frame |
| `g_991_uvc_record_state` | `0` idle, `1` armed/waiting for PC, `2` recording, `3` complete |
| `g_991_uvc_record_request_count` | increments once for each accepted short press |
| `g_991_uvc_record_frame_count` | increases from `0` during the current capture |
| `g_991_uvc_record_remaining_ms` | counts down from about `31000` to `0` |

Negative `g_991_uvc_state` values identify startup failures:

| Value | Meaning |
| ---: | --- |
| `-1` | UVC ThreadX thread could not be created |
| `-2` | H.264 encoder initialization failed |
| `-3` | USB UVC initialization failed |

## First hardware validation

1. Confirm the LCD camera image and face recognition still run normally.
2. Confirm that Windows detects `STM32 uvc`.
3. Start preview and verify `g_991_uvc_stream_active` becomes `1`.
4. Short-press USER1 and verify `g_991_uvc_record_state` changes from `1` to
   `2`, the frame count increases and the PC image moves.
5. Run 30-second record mode, short-press USER1 and play the saved MP4.
6. Confirm the board's AI counters continue increasing during recording.

USER1 short press is reserved for PC video capture while no enrollment is in
progress. Hold USER1 for at least two seconds and release it to start the older
30-sample on-board enrollment flow; subsequent short presses capture its
individual samples.
