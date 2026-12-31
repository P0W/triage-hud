#Requires -Version 7.4
# Exercise the GUI and first-run Engine without reading the builder's accounts or developer PATH.
param([Parameter(Mandatory)][string]$Executable)

$ErrorActionPreference = 'Stop'
$smoke = [IO.Directory]::CreateTempSubdirectory('HUD smoke ')
try {
    $start = [Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $Executable).Path)
    $start.WorkingDirectory = $smoke.FullName
    $start.UseShellExecute = $false
    $start.Environment.Clear()
    $start.Environment['SystemRoot'] = $env:SystemRoot
    $start.Environment['WINDIR'] = $env:SystemRoot
    $start.Environment['PATH'] = "$env:SystemRoot\System32;$env:SystemRoot"
    foreach ($key in 'USERPROFILE', 'APPDATA', 'LOCALAPPDATA', 'TEMP', 'TMP') {
        $start.Environment[$key] = $smoke.FullName
    }
    $start.Environment['BLOOD_UI_FORCE_WARP'] = '1'
    foreach ($scene in 'panel', 'setup') {
        $demo = if ($scene -eq 'panel') { '--demo home ' } else { '' }
        $start.Arguments = "${demo}--headless-render $scene.png --frames 3"
        $process = [Diagnostics.Process]::Start($start)
        if (!$process.WaitForExit(60000)) {
            $process.Kill()
            $process.WaitForExit()
            throw "Windows $scene timed out."
        }
        $image = Join-Path $smoke.FullName "$scene.png"
        if ($process.ExitCode -ne 0 -or !(Test-Path $image) -or (Get-Item $image).Length -lt 1024) {
            throw "The packaged HUD did not render $scene (exit $($process.ExitCode))."
        }
    }
    foreach ($file in 'config.toml', 'state.db') {
        if (!(Test-Path (Join-Path $smoke.FullName "triage-hud\$file"))) {
            throw "First launch did not create $file."
        }
    }
} finally {
    $smoke.Delete($true)
}
Write-Host "Started and rendered: $Executable"
