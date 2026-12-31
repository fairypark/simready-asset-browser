# Build, cook and launch only a new disposable game, never the editor source projects.
param(
    [Parameter(Mandatory=$true)][ValidateCount(1,2)][string[]]$Lab,
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.9\Engine',
    [switch]$Static,
    [string]$InstallZip,
    [switch]$D3D12,
    [switch]$DevelopmentCookOnly,
    [switch]$NoSubsteps
)
$ErrorActionPreference = 'Stop'
if ($DevelopmentCookOnly -and $D3D12) { throw 'Development only cooks. Use the default Shipping test to run both RHIs.' }
$configName = if ($DevelopmentCookOnly) { 'Development' } else { 'Shipping' }
if ($Static -and !$InstallZip) { throw 'Specify the matching prebuilt or locally built install ZIP for the static import case.' }
if (!$Static -and $InstallZip) { throw 'The independent GameReady check uses no plugin ZIP.' }
$project = & "$PSScriptRoot\NewCookProbe.ps1" -Engine $Engine -Lab $Lab -InstallZip $InstallZip -GameReadyOnly:(!$Static) -NoBrowser:(!$Static)
Write-Output "Cook lab $project"
$uproject = Join-Path $project 'SRProbe.uproject'
$reports = Join-Path $project 'Reports'
$editor = Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
if ($NoSubsteps) {
    $config = "$project\Config\DefaultEngine.ini"
    ((Get-Content -LiteralPath $config -Raw) -replace 'bSubstepping=True','bSubstepping=False') |
        Set-Content -LiteralPath $config -Encoding ascii
}
$map = Join-Path $PSScriptRoot 'CookProbe\make_map.py'
$mapArgs = @('"' + $uproject + '"')
$mapArgs += '-ExecutePythonScript="' + $map + '"'
$mapArgs += @('-RenderOffscreen','-NullRHI','-NoSaveConfig','-unattended','-NoP4','-NoSplash',
              '-NoLiveCoding','-NoSound','-NoTraceServer','-language=en')
$mapArgs += '-abslog="' + "$reports\map.log" + '"'
$create = Start-Process -FilePath $editor -ArgumentList $mapArgs -WindowStyle Hidden -PassThru
if (!$create.WaitForExit(240000) -or $create.ExitCode -ne 0 -or
    !(Select-String -LiteralPath "$reports\map.log" -SimpleMatch 'SR_SCENE PASS' -Quiet)) {
    throw 'Inspect map.log. No gameplay project was opened.'
}
Write-Output 'Saved test map with two specimens.'
& "$Engine\Build\BatchFiles\Build.bat" SRProbe Win64 $configName "-Project=$uproject" -WaitMutex -NoHotReload -MaxParallelActions=4 -NoP4 -UTF8Output *> "$reports\build.log"
if ($LASTEXITCODE) { throw 'Check build.log' }
Write-Output "Built Win64 $configName."
$cookArgs = @('BuildCookRun',"-project=$uproject",'-target=SRProbe','-platform=Win64',"-clientconfig=$configName",
    '-skipbuild','-nocompileeditor',"-unrealexe=$editor",'-installed','-cook','-map=/Game/SRProbeMap','-stage',
    '-pak','-iostore','-package','-archive',"-archivedirectory=$project\Drop",'-nodebuginfo','-noP4',
    '-unattended','-utf8output','-NoLogo','-NoLiveCoding',
    '-additionalcookeroptions=-unattended -NoSplash -NoSound -language=en -NoLiveCoding -NoSaveConfig -NoTraceServer')
& "$Engine\Build\BatchFiles\RunUAT.bat" @cookArgs *> "$reports\cook.log"
if ($LASTEXITCODE) { throw 'Check cook.log' }
Write-Output 'Cook, staging, IoStore and archive complete.'
# A stock installed Development target can listen for Trace control on
# 0.0.0.0:1985 even with -NoTraceServer. Never run that binary from this test.
$python = "$Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe"
$checks = @($project)
if ($Static) { $checks += '--static' }
if ($DevelopmentCookOnly) {
    $checks += '--cook-only'
} else {
    $cases = @('d3d11-60')
    if (!$Static) { $cases += @('d3d11-30','d3d11-120','impulse','slide') }
    if ($D3D12) {
        $cases += 'd3d12-60'
        $checks += '--d3d12'
    }
    foreach ($case in $cases) {
        & $python -I -B -X utf8 "$PSScriptRoot\watch_probe.py" $project $case
        if ($LASTEXITCODE) { throw "Inspect $case in Reports" }
    }
}
& $python -I -B -X utf8 "$PSScriptRoot\check_game.py" @checks
if ($LASTEXITCODE) { throw 'See validation error and Reports.' }
