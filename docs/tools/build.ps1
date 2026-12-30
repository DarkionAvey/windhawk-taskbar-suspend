param([Parameter(Mandatory)][string]$OutputDirectory, [string]$WindhawkDirectory = $env:WINDHAWK_HOME)
$ErrorActionPreference = 'Stop'
if (!$WindhawkDirectory) { $WindhawkDirectory = Join-Path $env:ProgramFiles 'Windhawk' }
$compiler = Join-Path $WindhawkDirectory 'Compiler\bin\clang++.exe'
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
& $compiler -target x86_64-w64-mingw32 (Join-Path $PSScriptRoot 'list-symbols.cpp') -o (Join-Path $OutputDirectory 'list-symbols.exe') -ldbghelp -static
if ($LASTEXITCODE) { throw 'list-symbols.cpp did not compile' }
& $compiler -target i686-w64-mingw32 -O1 (Join-Path $PSScriptRoot 'disassemble.cpp') -o (Join-Path $OutputDirectory 'disassemble.exe') -static
if ($LASTEXITCODE) { throw 'disassemble.cpp did not compile' }
