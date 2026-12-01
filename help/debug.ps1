<#
Headless debug of Appli over ST-Link, same flow as the VS Code "cmake" launch config:
start ST-LINK gdbserver (via the `cube` wrapper), load the ELF into RAM (0x34000400),
apply the N6 DBGMCU low-power-debug writes, run to main, then run extra gdb commands.

  powershell -File ../../tools/debug.ps1 [-Project <name>] [-Elf <path>] [-Commands "bt;next;info locals"] [-TimeoutSec 60]

The project is the one the current directory is in (or the only one under 003/projects/); -Elf defaults to its
Appli/build/<name>_Appli.elf.
The core is left halted (or wherever -Commands leave it); server and gdb are killed on exit.
Requires the board in the state where `-m 1` (AP1) is reachable; see doc/CLAUDE.md.
#>
param(
  [string]$Project,                                # project folder under 003/projects/ (default: from the current directory)
  [string]$Elf,
  [string]$Commands = "bt;info registers pc sp",   # gdb commands separated by ;
  [int]$TimeoutSec = 60,
  [int]$Port = 61234
)
. "$PSScriptRoot\project.ps1"
$proj    = Resolve-Project $Project
$root    = $proj.Dir
if (-not $Elf) { $Elf = "$root\Appli\build\$($proj.Name)_Appli.elf" }
$Elf     = (Resolve-Path $Elf -ErrorAction Stop).Path
$b       = "$env:LOCALAPPDATA\stm32cube\bundles"
$cp      = "$b\programmer\2.22.0+st.1\bin"
$gdb     = "$b\gnu-gdb-for-stm32\14.3.1+st.2\bin\arm-none-eabi-gdb.exe"
$cube    = (Get-ChildItem "$env:USERPROFILE\.vscode\extensions\stmicroelectronics.stm32cube-ide-core-*" -Recurse -Filter cube.exe | Select-Object -First 1).FullName
$tmp     = Join-Path $env:TEMP "stm32dbg"; New-Item -ItemType Directory -Force $tmp | Out-Null

Get-Process ST-LINK_gdbserver, arm-none-eabi-gdb -ErrorAction SilentlyContinue | Stop-Process -Force
$srv = Start-Process $cube -ArgumentList "stlink-gdbserver -cp `"$cp`" -k -d -m 1 -p $Port" -WorkingDirectory $root -PassThru `
  -RedirectStandardOutput "$tmp\server.out" -RedirectStandardError "$tmp\server.err" -WindowStyle Hidden
Start-Sleep 8

$script = @("set pagination off", "set confirm off", "target extended-remote localhost:$Port", "tbreak main", "load",
  "set *(unsigned int *)0x44001004 |= 0x100000", "set *(unsigned int *)0x44001004 |= 0x7",
  "set *(unsigned int *)0x44001010 |= 0x800", "set *(unsigned int *)0x4400101c |= 0x40000",
  "continue") + ($Commands -split ";")
$script | Set-Content "$tmp\cmds.gdb" -Encoding ascii
$g = Start-Process $gdb -ArgumentList "-batch -x `"$tmp\cmds.gdb`" `"$Elf`"" -PassThru `
  -RedirectStandardOutput "$tmp\gdb.out" -RedirectStandardError "$tmp\gdb.err" -WindowStyle Hidden
$g | Wait-Process -Timeout $TimeoutSec -ErrorAction SilentlyContinue
if (-not $g.HasExited) { "gdb still running after ${TimeoutSec}s (target running or hung); killing" }
Get-Content "$tmp\server.out" | Select-String "error|Error|Reason" 
Get-Content "$tmp\gdb.out", "$tmp\gdb.err"
Get-Process ST-LINK_gdbserver, arm-none-eabi-gdb -ErrorAction SilentlyContinue | Stop-Process -Force
Stop-Process -Id $srv.Id -Force -ErrorAction SilentlyContinue
