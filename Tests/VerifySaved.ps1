# Copy only generated assets to a fresh project. Does not run the Browser or download anything.
param(
    [Parameter(Mandatory=$true)][ValidateCount(1,2)][string[]]$Lab,
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.9\Engine',
    [switch]$WithoutUsdImporter,
    [switch]$UsdCoreOnly
)
$ErrorActionPreference = 'Stop'
if ($WithoutUsdImporter -and $UsdCoreOnly) { throw 'Select only one USD dependency mode.' }
$name = 'SR59Offline' + [guid]::NewGuid().ToString('N').Substring(0,8)
$root = Join-Path $env:TEMP $name
if (Test-Path -LiteralPath $root) { throw 'Unexpected temporary directory collision.' }
$dest = Join-Path $root 'Content\SimReady'
New-Item -ItemType Directory -Path $dest -Force | Out-Null
foreach ($id in $Lab) {
    if ($id -notmatch '^SR59UI[a-f0-9]{8}$') { throw 'Use the temporary project name from RunEditorCheck.' }
    $source = Join-Path $env:TEMP "$id\Content\SimReady"
    # This check targets the original static import even if physics was built later.
    $items = @(Get-ChildItem -LiteralPath $source -Recurse -File |
        Where-Object { !$_.FullName.Contains('\GameReady\') })
    if ($items.Count -ne 7) { throw 'Expected six generated assets and one receipt.' }
    foreach ($file in $items) {
        if ($file.Extension -ne '.uasset' -and $file.Name -ne 'Attribution.json') { throw 'Unexpected file.' }
        $relative = $file.FullName.Substring($source.Length + 1)
        if ($relative -notmatch '^(box_cardboard_a01|tape_clear_a01)_[0-9a-f]{24}\\[a-zA-Z0-9._\\]+$' -or $relative.Contains('..')) {
            throw 'Unexpected asset path.'
        }
        $copy = Join-Path $dest $relative
        if (Test-Path -LiteralPath $copy) { throw 'Repeated sample.' }
        New-Item -ItemType Directory -Path (Split-Path $copy) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $copy
    }
}
$project = Join-Path $root "$name.uproject"
$plugins = @(
    @{Name='PythonScriptPlugin'; Enabled=$true},
    @{Name='EditorScriptingUtilities'; Enabled=$true},
    @{Name='USDImporter'; Enabled=(!$WithoutUsdImporter -and !$UsdCoreOnly)}
)
if ($UsdCoreOnly) { $plugins += @{Name='USDCore'; Enabled=$true} }
if ($WithoutUsdImporter) { $plugins += @{Name='USDCore'; Enabled=$false} }
foreach ($extra in 'Fab','AIAssistant','AllToolsets','ModelContextProtocol','MCPClientToolset') {
    $plugins += @{Name=$extra; Enabled=$false}
}
@{FileVersion=3; EngineAssociation='5.9'; Plugins=$plugins} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $project -Encoding ascii
Copy-Item -LiteralPath "$PSScriptRoot\verify_saved.py" -Destination $root
$log = Join-Path $root 'offline.log'
Write-Output "Reload lab $root"
$argsList = @('"' + $project + '"')
# StaticMeshEditorSubsystem is initialized by the full editor, after the commandlet phase.
$argsList += '-ExecutePythonScript="' + "$root\verify_saved.py" + '"'
$argsList += @('-NullRHI','-RenderOffscreen','-unattended','-language=en','-NoSaveConfig','-NoP4','-NoSplash','-NoLiveCoding','-NoSound')
$argsList += '-abslog="' + $log + '"'
$editor = Start-Process -FilePath "$Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList $argsList -WindowStyle Hidden -PassThru
if (!$editor.WaitForExit(240000)) { throw 'Reload timeout. Inspect the disposable project.' }
if ($editor.ExitCode -ne 0 -or !(Select-String -LiteralPath $log -Pattern 'SR_SAVED PASS' -Quiet)) {
    throw 'Saved asset validation failed. Inspect offline.log in the new test folder.'
}
if (Select-String -LiteralPath $log -Pattern 'Mounting .*plugin (SimReadyBrowser|SRBrowserCheck)\s*$' -Quiet) {
    throw 'Unexpected Browser dependency.'
}
if (($WithoutUsdImporter -or $UsdCoreOnly) -and (Select-String -LiteralPath $log -Pattern 'Mounting .*plugin USDImporter\s*$' -Quiet)) {
    throw 'USDImporter was mounted by another plugin.'
}
if ($UsdCoreOnly -and !(Select-String -LiteralPath $log -Pattern 'Mounting .*plugin USDCore\s*$' -Quiet)) {
    throw 'Expected USDCore to be mounted.'
}
if (Select-String -LiteralPath $log -Pattern 'LoadErrors:|LogLinker: Warning:.*(/USDCore/|/Game/SimReady/)' -Quiet) {
    throw 'Unexpected package load failure. Check offline.log.'
}
$results = Get-Content -LiteralPath "$root\Saved\check-saved.json" -Raw -Encoding utf8 | ConvertFrom-Json
if (@($results).Count -ne $Lab.Count) { throw 'Missing report for a sample.' }
Write-Output 'PASS'
