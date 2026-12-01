param(
    [ValidateSet("list", "receive")]
    [string]$Mode = "receive",
    [string]$Port,
    [string]$Name,
    [int]$TimeoutSeconds = 120,
    [string]$OutputDirectory = (Join-Path $PSScriptRoot "..\Capture"),
    [switch]$Build,
    [ValidateSet("Debug", "Release")]
    [string]$BuildPreset = "Release",
    [switch]$Program
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$GalleryPath = Join-Path $ProjectRoot "Appli\Core\Src\face_gallery_generated.inc"
$ProgramScript = Join-Path $PSScriptRoot "program-standalone.ps1"

function Get-SerialDevices {
    @(Get-CimInstance Win32_SerialPort | Sort-Object DeviceID)
}

function Resolve-GuestPort {
    param([string]$RequestedPort)

    if ($RequestedPort) {
        return $RequestedPort
    }

    $devices = @(Get-SerialDevices)
    $matches = @($devices | Where-Object {
        ($_.Name -match "STM32|Guest Embedding|Virtual ComPort")
        -or ($_.PNPDeviceID -match "VID_0483")
    })

    if ($matches.Count -eq 1) {
        return $matches[0].DeviceID
    }

    if ($matches.Count -eq 0) {
        if ($devices.Count -eq 0) {
            throw "No serial ports were found. Connect the board USB device/data port to the PC, then reconnect or reset the board."
        }

        $ports = ($devices | ForEach-Object { "$($_.DeviceID): $($_.Name)" }) -join "; "
        throw "No STM32 virtual COM port was found. Detected serial ports: $ports. Run with -Mode list, then pass -Port COMx."
    }

    $ports = ($matches | ForEach-Object { $_.DeviceID }) -join ", "
    throw "More than one STM32 COM port was found ($ports). Pass -Port COMx."
}

function Resolve-ProfileName {
    param([string]$RequestedName)

    $resolved = $RequestedName
    if ([string]::IsNullOrWhiteSpace($resolved)) {
        $resolved = Read-Host "Enter the person's name (English, maximum 31 characters)"
    }

    $resolved = $resolved.Trim()
    if ($resolved -notmatch '^[A-Za-z0-9][A-Za-z0-9 _.-]{0,30}$') {
        throw "Invalid name '$resolved'. Use 1-31 English letters, numbers, spaces, dot, underscore, or hyphen."
    }

    return $resolved
}

function Test-TemplateLines {
    param([string[]]$TemplateLines)

    foreach ($line in $TemplateLines) {
        $fields = $line.Split(',')
        if ($fields.Count -ne 132 -or $fields[3] -ne "128") {
            throw "Invalid template line received for pose '$($fields[2])'."
        }

        foreach ($value in $fields[4..131]) {
            $parsed = 0.0
            if (-not [double]::TryParse(
                    $value,
                    [Globalization.NumberStyles]::Float,
                    [Globalization.CultureInfo]::InvariantCulture,
                    [ref]$parsed)) {
                throw "Invalid embedding value '$value' in pose '$($fields[2])'."
            }
        }
    }
}

function New-GalleryInclude {
    param(
        [string[]]$TemplateLines,
        [string]$ProfileName,
        [string]$Path
    )

    $builder = [System.Text.StringBuilder]::new()
    [void]$builder.AppendLine("const face_gallery_entry_t g_face_gallery[] = {")

    foreach ($line in $TemplateLines) {
        $fields = $line.Split(',')
        if ($fields.Count -ne 132 -or $fields[3] -ne "128") {
            throw "Invalid template line received for pose '$($fields[2])'."
        }

        $values = $fields[4..131]
        foreach ($value in $values) {
            $parsed = 0.0
            if (-not [double]::TryParse(
                    $value,
                    [Globalization.NumberStyles]::Float,
                    [Globalization.CultureInfo]::InvariantCulture,
                    [ref]$parsed)) {
                throw "Invalid embedding value '$value'."
            }
        }

        [void]$builder.AppendLine("    {")
        [void]$builder.AppendLine("        .name = `"$ProfileName`",")
        [void]$builder.AppendLine("        .embedding = {")
        for ($index = 0; $index -lt $values.Count; $index += 4) {
            $group = $values[$index..([Math]::Min($index + 3, $values.Count - 1))]
            $formatted = ($group | ForEach-Object { "${_}f" }) -join ", "
            [void]$builder.AppendLine("            $formatted,")
        }
        [void]$builder.AppendLine("        },")
        [void]$builder.AppendLine("    },")
    }

    [void]$builder.AppendLine("};")
    [void]$builder.AppendLine("")
    [void]$builder.AppendLine("const uint32_t g_face_gallery_count =")
    [void]$builder.AppendLine("    sizeof(g_face_gallery) / sizeof(g_face_gallery[0]);")
    [IO.File]::WriteAllText($Path, $builder.ToString(), [Text.UTF8Encoding]::new($false))
}

function Invoke-ApplicationBuild {
    param([ValidateSet("Debug", "Release")][string]$Preset)

    $cmake = Join-Path $env:LOCALAPPDATA "stm32cube\bundles\cmake\4.4.0+st.1\bin\cmake.exe"
    $ninjaDirectory = Join-Path $env:LOCALAPPDATA "stm32cube\bundles\ninja\1.13.2+st.1\bin"
    $applicationDirectory = Join-Path $ProjectRoot "Appli"

    if (-not (Test-Path -LiteralPath $cmake)) {
        throw "STM32 CMake was not found: $cmake"
    }
    if (-not (Test-Path -LiteralPath $ninjaDirectory)) {
        throw "STM32 Ninja was not found: $ninjaDirectory"
    }

    $previousPath = $env:PATH
    Push-Location $applicationDirectory
    try {
        $env:PATH = "$ninjaDirectory;$previousPath"
        Write-Host "Configuring application preset $Preset..."
        & $cmake --preset $Preset
        if ($LASTEXITCODE -ne 0) {
            throw "CMake configure failed with exit code $LASTEXITCODE."
        }

        Write-Host "Building application preset $Preset..."
        & $cmake --build --preset $Preset --parallel 8
        if ($LASTEXITCODE -ne 0) {
            throw "Application build failed with exit code $LASTEXITCODE."
        }
    }
    finally {
        $env:PATH = $previousPath
        Pop-Location
    }
}

if ($Mode -eq "list") {
    $devices = Get-SerialDevices
    if ($devices.Count -eq 0) {
        Write-Host "No serial ports found."
        exit 0
    }

    $devices | Format-Table DeviceID, Name, PNPDeviceID -AutoSize
    exit 0
}

$selectedPort = Resolve-GuestPort -RequestedPort $Port
$serial = [System.IO.Ports.SerialPort]::new(
    $selectedPort,
    115200,
    [System.IO.Ports.Parity]::None,
    8,
    [System.IO.Ports.StopBits]::One)
$serial.ReadTimeout = 1000
$serial.WriteTimeout = 1000
$serial.DtrEnable = $true
$serial.RtsEnable = $true
$serial.NewLine = "`n"

$received = [System.Collections.Generic.List[string]]::new()
$templates = [System.Collections.Generic.List[string]]::new()
$collecting = $false
$complete = $false
$timer = [Diagnostics.Stopwatch]::StartNew()

try {
    $serial.Open()
    $serial.DiscardInBuffer()
    Write-Host "Listening on $selectedPort for a guest profile."
    Write-Host "Short-press TAMP on the board now."

    while ($timer.Elapsed.TotalSeconds -lt $TimeoutSeconds) {
        try {
            $line = $serial.ReadLine().Trim()
        }
        catch [System.TimeoutException] {
            continue
        }

        if ($line -eq "FACEID_PROFILE,guest,3,128") {
            $collecting = $true
            $received.Clear()
            $templates.Clear()
        }

        if (-not $collecting) {
            continue
        }

        $received.Add($line)
        if ($line.StartsWith("FACEID_TEMPLATE,guest,")) {
            $templates.Add($line)
            Write-Host "Received template $($templates.Count)/3."
        }

        if ($line -eq "FACEID_PROFILE_END,guest") {
            $complete = $true
            break
        }
    }
}
finally {
    if ($serial.IsOpen) {
        $serial.Close()
    }
    $serial.Dispose()
}

if (-not $complete) {
    throw "Timed out before a complete guest profile arrived. Keep this script open, then press TAMP once."
}
if ($templates.Count -ne 3) {
    throw "The profile ended with $($templates.Count) templates; expected 3."
}

Test-TemplateLines -TemplateLines $templates.ToArray()
[IO.Directory]::CreateDirectory($OutputDirectory) | Out-Null
$profileName = Resolve-ProfileName -RequestedName $Name
$safeName = $profileName.Replace(" ", "_")
$timestamp = Get-Date -Format "yyyyMMdd-HHmmss"
$profilePath = Join-Path $OutputDirectory "$safeName-$timestamp.csv"
$includePath = Join-Path $OutputDirectory "face_gallery_$safeName-$timestamp.inc"
[IO.File]::WriteAllLines($profilePath, $received.ToArray(), [Text.UTF8Encoding]::new($false))
New-GalleryInclude -TemplateLines $templates -ProfileName $profileName -Path $includePath
Copy-Item -LiteralPath $includePath -Destination $GalleryPath -Force

Write-Host "Guest profile received and named '$profileName'."
Write-Host "Raw profile: $profilePath"
Write-Host "Archived include: $includePath"
Write-Host "Project gallery updated: $GalleryPath"

$shouldBuild = $Build.IsPresent -or $Program.IsPresent
$effectivePreset = if ($Program.IsPresent) { "Release" } else { $BuildPreset }

if ($shouldBuild) {
    Invoke-ApplicationBuild -Preset $effectivePreset
    Write-Host "$effectivePreset application build completed."
}
else {
    Write-Host "Next: build the Debug or Release application to include '$profileName'."
}

if ($Program.IsPresent) {
    [void](Read-Host "Stop any active VS Code Debug session, then press Enter to program")
    Write-Host "Programming the named Release application image..."
    & $ProgramScript -ApplicationOnly
    Write-Host "Named profile '$profileName' was deployed to the board application."
}
