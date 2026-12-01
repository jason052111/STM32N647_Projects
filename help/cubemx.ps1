<#
Headless STM32CubeMX (no UI, `-q` script mode, UM1718 section 3.3.2): load the .ioc, run CubeMX CLI commands, exit.

  powershell -File ../../tools/cubemx.ps1                                # regenerate the project in place (project generate)
  powershell -File ../../tools/cubemx.ps1 -Check                         # regenerate a scratch copy, report the diff; repo untouched
  powershell -File ../../tools/cubemx.ps1 -Commands "get mcu name;export script C:\tmp\cfg.txt"   # ';'-separated CLI commands

The project is the one the current directory is in (or the only one under 003/projects/); override with -Project <name>.

-Commands run after `config load`; `exit` is appended. Without -Check the default `project generate` rewrites files in
the repo (USER CODE blocks are kept). Output: CubeMX's command echo/results with INFO/WARN log lines filtered out
(full log in $env:TEMP\stm32cubemx). Any command answering `KO` makes the script exit 1.
#>
param(
  [string]$Project,                         # project folder under 003/projects/ (default: from the current directory)
  [string]$Commands = "project generate",   # CubeMX CLI commands separated by ;
  [switch]$Check,
  [int]$TimeoutSec = 300
)
$cubemx = "$env:LOCALAPPDATA\Programs\STM32CubeMX"
$tmp    = Join-Path $env:TEMP "stm32cubemx"; New-Item -ItemType Directory -Force $tmp | Out-Null
. "$PSScriptRoot\project.ps1"
$Ioc    = (Resolve-Project $Project).Ioc

if ($Check) {
  # Check out the tracked files as they are in the working tree (`git stash create` snapshots them without touching
  # the tree or the stash list; it prints nothing when the tree is clean) in a throwaway clone and generate there.
  # The repository root (003/) is two levels above the project folder, so keep the .ioc path relative to it.
  $root = (git -C $PSScriptRoot rev-parse --show-toplevel)
  $rel  = (git -C (Split-Path $Ioc) rev-parse --show-prefix) + (Split-Path $Ioc -Leaf)
  $snap = git -C $root stash create; if (-not $snap) { $snap = git -C $root rev-parse HEAD }
  $proj = Join-Path $tmp "check"
  if (Test-Path $proj) { Remove-Item -Recurse -Force $proj }
  git clone -q --shared --no-checkout $root $proj
  git -C $proj checkout -q --detach $snap
  $Ioc = Join-Path $proj $rel
  $Commands = "project generate"
}

$script = @("config load `"$Ioc`"") + ($Commands -split ";" | ForEach-Object { $_.Trim() } | Where-Object { $_ }) + "exit"
$script | Set-Content "$tmp\script.txt" -Encoding ascii
# JVM flags from the manual / STM32CubeMX.l4j.ini
$jargs = @("--add-opens", "java.desktop/java.awt=ALL-UNNAMED", "--add-exports", "java.desktop/sun.awt=ALL-UNNAMED",
  "-Djavax.net.ssl.trustStoreType=WINDOWS-ROOT", "-Dfile.encoding=UTF8", "-jar", "`"$cubemx\STM32CubeMX.exe`"",
  "-q", "`"$tmp\script.txt`"")
$p = Start-Process "$cubemx\jre\bin\java.exe" -ArgumentList $jargs -WorkingDirectory $cubemx -PassThru -NoNewWindow `
  -RedirectStandardOutput "$tmp\cubemx.out" -RedirectStandardError "$tmp\cubemx.err"
if (-not $p.WaitForExit($TimeoutSec * 1000)) { $p.Kill(); "CubeMX still running after ${TimeoutSec}s; killed" }

$out = Get-Content "$tmp\cubemx.out"
$out | Where-Object { $_ -notmatch '^\d{4}-\d\d-\d\d [\d:,]+ \[(INFO|WARN)\]' -and $_ -notmatch '^(log4j|Configure log4j)' }
$failed = [bool]($out | Where-Object { $_ -eq "KO" })

if ($Check) {
  # CubeMX writes LF; .gitattributes (text=auto) normalises it, so only real content changes are listed.
  "--- regenerated vs working tree (ignoring line endings) ---"
  git -C $proj add -A 2>$null
  $diff = git -C $proj diff --cached --ignore-cr-at-eol --stat HEAD
  if ($diff) { $diff; "details: git -C `"$proj`" diff --cached --ignore-cr-at-eol" } else { "no differences" }
}
if ($failed) { exit 1 }
