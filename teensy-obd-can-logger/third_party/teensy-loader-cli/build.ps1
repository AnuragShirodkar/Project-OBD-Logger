param([string]$Compiler = 'gcc')
$ErrorActionPreference = 'Stop'
$source = Join-Path $PSScriptRoot 'source/teensy_loader_cli.c'
$binary = Join-Path $PSScriptRoot 'bin/teensy_loader_cli.exe'
New-Item -ItemType Directory -Force (Split-Path $binary) | Out-Null
& $Compiler -O2 -Wall -s -DUSE_WIN32 -o $binary $source -lhid -lsetupapi -lwinmm
if ($LASTEXITCODE -ne 0) { throw 'Loader compilation failed' }
Get-FileHash -Algorithm SHA256 $binary
