param(
    [bool]$IncludeFaceId = $true,
    [switch]$ApplicationOnly,
    [string]$Programmer = "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe",
    [string]$Loader = (Join-Path (Split-Path -Parent $PSScriptRoot) "Binary\MX66U1G45G_N657_Custom.stldr")
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$BinaryDir = Join-Path $ProjectRoot "Binary"

if (-not (Test-Path -LiteralPath $Programmer)) {
    throw "STM32CubeProgrammer CLI not found: $Programmer"
}
if (-not (Test-Path -LiteralPath $Loader)) {
    throw "External loader not found: $Loader"
}

$Images = @((Join-Path $BinaryDir "appli.hex"))
if (-not $ApplicationOnly) {
    $Images += Join-Path $BinaryDir "network-data.hex"
    if ($IncludeFaceId) {
        $Images += Join-Path $BinaryDir "faceid-data.hex"
    }

    # Program FSBL last so an interrupted install does not boot a partial image.
    $Images += Join-Path $BinaryDir "fsbl.hex"
}

foreach ($Image in $Images) {
    if (-not (Test-Path -LiteralPath $Image)) {
        throw "Build output not found: $Image"
    }

    Write-Host "Programming and verifying $(Split-Path -Leaf $Image)..."
    & $Programmer -c port=SWD mode=UR reset=HWrst -el $Loader -d $Image -v
    if ($LASTEXITCODE -ne 0) {
        throw "Programming failed for $Image (exit code $LASTEXITCODE)"
    }
}

Write-Host "Resetting the board..."
& $Programmer -c port=SWD mode=UR reset=HWrst -rst
if ($LASTEXITCODE -ne 0) {
    Write-Warning "All images were programmed and verified, but the automatic reset could not start the MCU. Power-cycle the board manually."
} else {
    Write-Host "Board reset completed."
}

if ($ApplicationOnly) {
    Write-Host "Standalone application image was programmed and verified successfully."
} else {
    Write-Host "Standalone XSPI2 images were programmed and verified successfully."
}

