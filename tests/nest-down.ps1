<#
.SYNOPSIS
    Checks what Nest Down does with each kind of selection, without Illustrator.

.DESCRIPTION
    Builds tests\NestDown\NestDown.cpp with the plugin's own source and the SDK's
    sample framework, and runs it. The exit code is 0 when every case passes.

.PARAMETER Sdk
    The Adobe Illustrator 2026 or 2027 SDK. The AISDK environment variable by default.
#>
[CmdletBinding()]
param([string] $Sdk = $env:AISDK)

$ErrorActionPreference = 'Stop'

$repo = Split-Path -Parent $PSScriptRoot
if (-not $Sdk) { throw 'Pass -Sdk, or set AISDK, to point at the Adobe Illustrator 2026 or 2027 SDK.' }
if (-not (Test-Path -LiteralPath (Join-Path $Sdk 'illustratorapi\illustrator\AIArt.h'))) {
    throw "That does not look like a complete Illustrator SDK: $Sdk"
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw 'vswhere.exe not found; install Visual Studio 2022 or the Build Tools.' }
$install = & $vswhere -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath |
           Select-Object -First 1
if (-not $install) { throw 'No Visual Studio installation with the C++ tools was found.' }
$vcvars = Join-Path $install 'VC\Auxiliary\Build\vcvars64.bat'

# Built in a folder of its own with a plain ASCII path, because cmd.exe cannot
# change into every folder this repository may live in.
$stage = Join-Path ([System.IO.Path]::GetTempPath()) ('subgroup-nest-down-' + [guid]::NewGuid().ToString('N'))
$null = New-Item -ItemType Directory -Path $stage
Push-Location $stage
try {
    $dumped = cmd /c "call `"$vcvars`" > nul 2>&1 && set"
    if (-not $dumped) { throw 'vcvars64.bat produced no environment.' }
    foreach ($line in $dumped) {
        if ($line -match '^([^=]+)=(.*)$' -and $matches[1] -notmatch '^(PROMPT|TERM)$') {
            [Environment]::SetEnvironmentVariable($matches[1], $matches[2], 'Process')
        }
    }

    $includes = foreach ($folder in 'samplecode\common\includes', 'samplecode\common\win', 'illustratorapi\adm',
                                    'illustratorapi\ate', 'illustratorapi\illustrator',
                                    'illustratorapi\illustrator\actions', 'illustratorapi\pica_sp',
                                    'illustratorapi\illustrator\legacy') {
        '-I' + (Join-Path $Sdk $folder)
    }
    $source = Join-Path $repo 'plugin\Source'
    $common = Join-Path $Sdk 'samplecode\common\source'
    $files = @(
        (Join-Path $repo 'tests\NestDown\NestDown.cpp')
        (Join-Path $source 'SubgroupSuites.cpp')
        (Join-Path $source 'SubgroupAbout.cpp')
        (Join-Path $source 'HostLook.cpp')
        (Join-Path $common 'AppContext.cpp')
        (Join-Path $common 'Main.cpp')
        (Join-Path $common 'Plugin.cpp')
        (Join-Path $common 'SDKAboutPluginsHelper.cpp')
        (Join-Path $common 'Suites.cpp')
        (Join-Path $Sdk 'illustratorapi\illustrator\IAIUnicodeString.cpp')
    )
    $out = & cl.exe -nologo -EHsc -MD -GR -Zp8 -W3 -std:c++17 -Zc:wchar_t- -Zc:sizedDealloc- -DNDEBUG -D_ALLOW_KEYWORD_MACROS -D_WINDOWS -DWIN_ENV "-FIpragma.h" `
             "-I$source" "-I$(Join-Path $repo 'plugin\Resources\Win')" $includes $files -Fe:nest-down.exe `
             -link -SUBSYSTEM:CONSOLE user32.lib gdi32.lib comctl32.lib shell32.lib
    if ($LASTEXITCODE -ne 0) { $out | Write-Output; throw "cl.exe failed with exit code $LASTEXITCODE." }

    & .\nest-down.exe
    $code = $LASTEXITCODE
}
finally {
    Pop-Location
    [System.IO.Directory]::Delete($stage, $true)
}
exit $code
