#Requires -Version 7.4
param(
    [Parameter(Mandatory)][string]$OutputDirectory,
    [ValidateSet('x64', 'arm64')][string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
# x64 packages run on any x64 PC. ARM64 uses Blood's own baseline for that target.
$env:BLOOD_CPU = if ($Architecture -eq 'x64') { 'x86-64' } else { $null }
$blood = (Get-Command blood.exe).Source
$prefix = Split-Path (Split-Path $blood)
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$component = @{
    x64 = 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'
    arm64 = 'Microsoft.VisualStudio.Component.VC.Tools.ARM64'
}[$Architecture]
$vs = & $vswhere -latest -products '*' -requires $component -property installationPath
if (!$vs) { throw "The build machine needs the Visual Studio C++ build tools for $Architecture ($component)." }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -Arch ($Architecture -replace 'x64', 'amd64') -HostArch amd64 -SkipAutomaticLocation | Out-Null
if ($Architecture -eq 'arm64') { $env:INCLUDE = "$PSScriptRoot\windows-arm64;$env:INCLUDE" }
$dumpbin = (Get-Command dumpbin.exe).Source
$crt = Get-ChildItem "$vs\VC\Redist\MSVC\*\$Architecture\Microsoft.VC*.CRT" -Directory |
    Sort-Object { [version]$_.Parent.Parent.Name } -Descending | Select-Object -First 1

# Always stage in a new folder. Never archive a working tree, local config or CLI home.
$out = (New-Item -ItemType Directory -Path $OutputDirectory).FullName
$package = (New-Item -ItemType Directory -Path "$out\Triage HUD").FullName
$exe = Join-Path $package 'TriageHUD.exe'
Push-Location "$PSScriptRoot\.."
try {
    & $blood pkg fetch
    & $blood build --frozen --opt 2 --target "windows-$Architecture" triage_hud.main -o "$out\TriageHUD.exe"
    Move-Item "$out\TriageHUD.exe" $exe
    Copy-Item LICENSE $package
    Copy-Item "$prefix\LICENSE" "$package\Blood-LICENSE"
    Copy-Item "$prefix\THIRD-PARTY-NOTICES.md", "$prefix\UNICODE-LICENSE.txt" $package
} finally {
    Pop-Location
}

# Blood links the Windows UCRT dynamically. Ship the app-local VC runtime when
# imported, even when the build runner already has it installed system-wide.
$imports = & $dumpbin /nologo /dependents $exe
foreach ($line in $imports) {
    $dll = $line.Trim()
    if ($dll -notmatch '^[\w.-]+\.dll$') { continue }
    if ($dll -match '^(vcruntime|msvcp|concrt)14[\d_]*\.dll$') {
        if (!$crt) { throw "Missing redistributable for $dll" }
        Copy-Item (Join-Path $crt.FullName $dll) $package
    } elseif ($dll -notmatch '^(api-ms-win-|ext-ms-win-)' -and !(Test-Path "$env:SystemRoot\System32\$dll")) {
        throw "Unexpected runtime dependency: $dll"
    }
}

# An x64 PC cannot start an ARM64 program.
if ($Architecture -eq 'arm64' -and [Runtime.InteropServices.RuntimeInformation]::OSArchitecture -ne 'Arm64') {
    Write-Warning 'Built but not started: check the ARM64 package on an ARM64 PC before sharing it.'
} else {
    & "$PSScriptRoot\smoke-windows.ps1" -Executable $exe
}

$zip = Join-Path $out "TriageHUD-windows-$Architecture.zip"
[IO.Compression.ZipFile]::CreateFromDirectory($package, $zip)
$hash = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
"$hash  TriageHUD-windows-$Architecture.zip" | Set-Content -LiteralPath "$zip.sha256" -Encoding ascii
Write-Host "Portable package: $zip ($hash)"
