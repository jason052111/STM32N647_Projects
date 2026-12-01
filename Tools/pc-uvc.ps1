param(
    [ValidateSet("list", "preview", "record", "diagnose")]
    [string]$Mode = "preview",

    [string]$DeviceName = "STM32 uvc",

    [string]$OutputPath = "",

    [ValidateRange(1, 3600)]
    [int]$DurationSeconds = 10,

    [ValidateRange(1, 120)]
    [int]$FrameRate = 5,

    [ValidateRange(16, 4096)]
    [int]$Width = 800,

    [ValidateRange(16, 4096)]
    [int]$Height = 480
)

$ErrorActionPreference = "Stop"

function Get-RequiredCommand {
    param([Parameter(Mandatory = $true)][string]$Name)

    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if ($null -eq $command) {
        throw "$Name was not found. Install FFmpeg with: winget install --id Gyan.FFmpeg -e"
    }

    return $command.Source
}

$ffmpeg = Get-RequiredCommand "ffmpeg"
$ffprobe = Get-RequiredCommand "ffprobe"

if ($Mode -eq "list") {
    Write-Host "DirectShow video devices detected by FFmpeg:"
    $commandLine = '"{0}" -hide_banner -list_devices true -f dshow -i dummy 2>&1' -f $ffmpeg
    & $env:ComSpec /d /c $commandLine
    exit 0
}

$videoSize = "${Width}x${Height}"
$inputName = "video=$DeviceName"

if ($Mode -eq "preview") {
    $ffplay = Get-RequiredCommand "ffplay"
    Write-Host "Opening $DeviceName at $videoSize, $FrameRate fps."
    Write-Host "Short-press USER1 to send about 30 seconds of video. Press Q to close."
    & $ffplay -hide_banner -fflags +genpts -framedrop -f dshow `
        -rtbufsize 64M `
        -video_size $videoSize -framerate $FrameRate -pixel_format yuyv422 `
        -i $inputName
    exit $LASTEXITCODE
}

if ([string]::IsNullOrWhiteSpace($OutputPath)) {
    $timestamp = Get-Date -Format "yyyyMMdd-HHmmss"
    $extension = if ($Mode -eq "diagnose") { "yuy2" } else { "mp4" }
    $OutputPath = Join-Path $PSScriptRoot "..\Capture\stm32-$timestamp.$extension"
}

$fullOutputPath = [System.IO.Path]::GetFullPath($OutputPath)
$outputDirectory = Split-Path -Parent $fullOutputPath
if (-not (Test-Path -LiteralPath $outputDirectory)) {
    New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
}

if ($Mode -eq "diagnose") {
    Write-Host "Waiting for USER1, then capturing raw YUY2 from $DeviceName to $fullOutputPath for $DurationSeconds seconds..."
    Write-Host "Short-press USER1 now. DirectShow may not print 'Input #0' until the first frame arrives."
    Write-Host "If no frame counter appears after 20 seconds, press Q once to stop."
    & $ffmpeg -hide_banner -y -fflags +genpts `
        -use_wallclock_as_timestamps 1 -f dshow -rtbufsize 64M `
        -video_size $videoSize -framerate $FrameRate -pixel_format yuyv422 `
        -i $inputName -t $DurationSeconds -map 0:v:0 -an -c:v copy `
        -f rawvideo $fullOutputPath
    $ffmpegExitCode = $LASTEXITCODE

    if (-not (Test-Path -LiteralPath $fullOutputPath)) {
        Write-Warning "FFmpeg did not open the UVC stream or create a capture file."
        exit 0
    }

    $capture = Get-Item -LiteralPath $fullOutputPath
    if ($ffmpegExitCode -ne 0) {
        Write-Warning "FFmpeg was stopped by the wall-clock watchdog (exit code $ffmpegExitCode)."
    }
    if ($capture.Length -eq 0) {
        Write-Warning "No complete UVC video frame reached the PC. Check the LCD F/E/P/D counters."
    }
    Write-Host "Diagnostic capture complete: $($capture.FullName) ($($capture.Length) bytes)"
    exit 0
}

Write-Host "Waiting for USER1, then recording $DeviceName to $fullOutputPath for $DurationSeconds seconds..."
Write-Host "Short-press USER1 once after this message appears."
Write-Host "The PC uses frame arrival time and stops automatically after $DurationSeconds seconds."
& $ffmpeg -hide_banner -y -fflags +genpts -err_detect ignore_err `
    -use_wallclock_as_timestamps 1 -f dshow -rtbufsize 64M `
    -video_size $videoSize -framerate $FrameRate -pixel_format yuyv422 `
    -i $inputName -map 0:v:0 -an -vf "setpts=PTS-STARTPTS" `
    -t $DurationSeconds -fps_mode vfr `
    -c:v libx264 -preset veryfast -crf 20 `
    -pix_fmt yuv420p `
    -movflags +faststart $fullOutputPath

$ffmpegExitCode = $LASTEXITCODE
if (-not (Test-Path -LiteralPath $fullOutputPath)) {
    throw "FFmpeg recording failed with exit code $LASTEXITCODE."
}

$durationText = & $ffprobe -v error -show_entries format=duration `
    -of default=noprint_wrappers=1:nokey=1 $fullOutputPath
if ($LASTEXITCODE -ne 0) {
    throw "The recording file was created but FFprobe could not validate it."
}

$duration = [double]::Parse(
    ($durationText | Select-Object -First 1),
    [System.Globalization.CultureInfo]::InvariantCulture)
$capture = Get-Item -LiteralPath $fullOutputPath

if ($ffmpegExitCode -ne 0) {
    Write-Warning "The UVC stream ended with FFmpeg code $ffmpegExitCode, but the MP4 was finalized and validated."
}

Write-Host ("Recording complete: {0} ({1:N1} seconds, {2} bytes)" -f `
    $capture.FullName, $duration, $capture.Length)
