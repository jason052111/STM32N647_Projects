param(
    [string]$Programmer = "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe",
    [string]$Loader = (Join-Path (Split-Path -Parent $PSScriptRoot) "Binary\MX66U1G45G_N657_Custom.stldr")
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path -LiteralPath $Programmer)) {
    throw "STM32CubeProgrammer CLI not found: $Programmer"
}
if (-not (Test-Path -LiteralPath $Loader)) {
    throw "External loader not found: $Loader"
}

Write-Host "Reading 16 bytes from XSPI2 at 0x70000000 (no erase/write)..."
& $Programmer -c port=SWD mode=UR reset=HWrst -el $Loader -r8 0x70000000 0x10
if ($LASTEXITCODE -ne 0) {
    throw "External-loader read test failed with exit code $LASTEXITCODE"
}

Write-Host "External-loader read test passed."

