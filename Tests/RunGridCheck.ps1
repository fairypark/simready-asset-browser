# Catalog-only smoke test. A disposable project copy can override an older engine installation.
param(
    [Parameter(Mandatory=$true)][string]$InstallZip,
    [Parameter(Mandatory=$true)][string]$FixturePackage,
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.9\Engine',
    [ValidateSet('ko','en')][string]$Language='en',
    [switch]$IconsOnly,
    [switch]$WideLayout,
    [switch]$BottomDock,
    [switch]$ReopenDock,
    [switch]$Baseline016,
    [switch]$UseEnginePlugin,
    [string]$EngineLayout,
    [string]$PreviousGrid
)
$ErrorActionPreference='Stop'
if ($ReopenDock -and !$BottomDock) { throw 'Use -ReopenDock with -BottomDock.' }
if ($EngineLayout) {
    $EngineLayout=(Resolve-Path -LiteralPath $EngineLayout).Path
    if (!$UseEnginePlugin -or
        (Get-FileHash "$EngineLayout\Binaries\Win64\UnrealEditor.exe").Hash -ne
        (Get-FileHash "$Engine\Binaries\Win64\UnrealEditor.exe").Hash) { throw 'Expected a matching test installation.' }
}
$lookup=if ($EngineLayout) { $EngineLayout } else { $Engine }
$enginePlugin=Join-Path $lookup 'Plugins\Marketplace\SimReadyBrowser'
$fixture=(Resolve-Path -LiteralPath $FixturePackage).Path
$zip=(Resolve-Path -LiteralPath $InstallZip).Path
$version=(Get-Content "$PSScriptRoot\..\SimReadyBrowser\SimReadyBrowser.uplugin" -Encoding utf8 -Raw|ConvertFrom-Json).VersionName
if (($IconsOnly -and $WideLayout) -or ($BottomDock -and ($IconsOnly -or $WideLayout))) { throw 'Select one grid check at a time.' }
if ($Baseline016) {
    if (!$WideLayout -or $UseEnginePlugin -or
        (Get-FileHash -LiteralPath $zip).Hash -ne '8D2788F54CA4CD49FFB86D2FAD7792A235C222B07EB11514AFF0A303FD59FDF9') {
        throw 'Use the published 0.1.6 prebuilt in an isolated project for the layout baseline.'
    }
    $version='0.1.6'
}
if (!(Test-Path "$fixture\Binaries\Win64\UnrealEditor-SRBrowserCheck.dll")) { throw 'Build the fixture first.' }
$label='SRGrid'+[guid]::NewGuid().ToString('N').Substring(0,8)
$root=Join-Path $env:TEMP $label
$log="$root\grid.log"
$cache=$root+'-cache'
$project="$root\$label.uproject"
if ((Test-Path $root) -or (Test-Path $cache)) { throw 'Unexpected temporary path' }
New-Item -ItemType Directory -Path "$root\Content","$root\Plugins","$root\Config","$cache" | Out-Null
Write-Output "Grid lab $root"
Write-Output "Preview cache $cache"
$descriptor=@{FileVersion=3;EngineAssociation='5.9';Plugins=@(
    @{Name='SimReadyBrowser'; Enabled=$true; TargetAllowList=@('Editor')},
    @{Name='SRBrowserCheck'; Enabled=$true; TargetAllowList=@('Editor')},
    @{Name='Fab'; Enabled=$false},@{Name='AIAssistant';Enabled=$false},
    @{Name='ModelContextProtocol';Enabled=$false},@{Name='MCPClientToolset';Enabled=$false},
    @{Name='AllToolsets';Enabled=$false}
)}
$descriptor | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $project -Encoding ascii
Copy-Item -LiteralPath $fixture -Destination "$root\Plugins\SRBrowserCheck" -Recurse
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[IO.Compression.ZipFile]::OpenRead($zip)
try {
    $expected=@('SimReadyBrowser.uplugin','LICENSE','CHANGELOG.md','BINARY-TERMS.md','INSTALL.md',
        'Binaries/Win64/UnrealEditor-SimReadyBrowser.dll','Binaries/Win64/UnrealEditor.modules','Binaries/Win64/UnrealEditor.uclasses',
        'Resources/provider.py','Resources/game_assets.py','Resources/import_asset.py',
        'Resources/SimReady.svg','Resources/Icon128.png',
        'Source/SimReadyBrowser/SimReadyBrowser.Build.cs','Source/SimReadyBrowser/Private/Provider.h',
        'Source/SimReadyBrowser/Private/BrowserGrid.h','Source/SimReadyBrowser/Private/BrowserText.h',
        'Source/SimReadyBrowser/Private/SimReadyBrowser.cpp','Source/SimReadyBrowser/Private/SimReadyBakingLibrary.h',
        'Source/SimReadyBrowser/Private/SimReadyBakingLibrary.cpp')|ForEach-Object {"SimReadyBrowser/$_"}
    if ($archive.Entries.Count -ne $expected.Count -or (Compare-Object $expected $archive.Entries.FullName -CaseSensitive)) {
        throw 'Unexpected archive contents.'
    }
    if (!$UseEnginePlugin) { [IO.Compression.ZipFile]::ExtractToDirectory($zip,"$root\Plugins") }
    $base=if ($UseEnginePlugin) { Split-Path $enginePlugin } else { "$root\Plugins" }
    foreach ($entry in $archive.Entries) {
        $stream=$entry.Open()
        try { $hash=(Get-FileHash -InputStream $stream -Algorithm SHA256).Hash } finally { $stream.Dispose() }
        if ((Get-FileHash -LiteralPath (Join-Path $base $entry.FullName)).Hash -ne $hash) { throw 'Installed bytes differ from archive' }
    }
} finally { $archive.Dispose() }
Write-Output "ZIP $((Get-FileHash $zip).Hash) entries=$($expected.Count)"
if ($PreviousGrid) {
    $prev=(Resolve-Path -LiteralPath $PreviousGrid).Path
    if ((Split-Path $prev) -ne [IO.Path]::GetFullPath($env:TEMP).TrimEnd('\') -or
        (Split-Path $prev -Leaf) -notmatch '^SRGrid[a-f0-9]{8}$' -or !(Test-Path "$prev\grid.log") -or
        (Get-Item "${prev}-cache").Attributes -band [IO.FileAttributes]::ReparsePoint -or
        (Get-Item $prev).Attributes -band [IO.FileAttributes]::ReparsePoint -or
        (Get-ChildItem "${prev}-cache" -Force -Recurse -Attributes ReparsePoint | Select-Object -First 1)) {
        throw 'Only an isolated grid test can provide preview files.'
    }
    New-Item -ItemType Directory -Path "$cache\unreal-v1" | Out-Null
    foreach ($dir in 'submissions','namespaces','info') {
        if (Test-Path "${prev}-cache\unreal-v1\$dir") {
            Copy-Item -LiteralPath "${prev}-cache\unreal-v1\$dir" -Destination "$cache\unreal-v1" -Recurse
        }
    }
}
function Invoke-SimReadyGridPass([string]$log) {
    $prior=$env:SIMREADY_CACHE
    try {
        $env:SIMREADY_CACHE="$cache"
        # A user's saved dock can otherwise place the test tab inside the main window.
        # UE also derives the global layout JSON name from this file's basename.
        $options=@(('"' + $project + '"'),'/Engine/Maps/Entry','-SRScrollCheck','-unattended','-NoP4',
            ('-EditorLayoutIni="' + $root + '\Config\' + $label + '.ini"'),
            '-NoLiveCoding','-NoAutoSave','-NoSaveConfig','-NoSound','-NoSplash','-NoRestoreOpenAssetTabs',
            '-NoTraceServer','-NoBackgroundThrottle','-RenderOffscreen','-windowed','-ResX=1440','-ResY=950',
            '-LogCmds="LogSimReady Verbose"','-ExecCmds="t.MaxFPS 20"','-seconds=270',
            ('-UserDir="' + $root + '"'),"-language=$Language",('-abslog="' + $log + '"'))
        if ($IconsOnly) { $options+='-SRIconsOnly' }
        if ($WideLayout) { $options+='-SRWideLayout' }
        if ($BottomDock) { $options+='-SRBottomDock' }
        if ($Baseline016) { $options+='-SRBaseline016' }
        if ($EngineLayout) { $options+=('-basedir="' + $EngineLayout + '\Binaries\Win64"') }
        $options+=@('-NoCompile','-NoCompileEditor','-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
        $proc=Start-Process -FilePath "$Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $options -WindowStyle Hidden -PassThru
        Write-Output "Isolated editor $($proc.Id)"
        $candidate=Join-Path $base 'SimReadyBrowser\Binaries\Win64\UnrealEditor-SimReadyBrowser.dll'
        $confirmed=$false
        $limit=[Diagnostics.Stopwatch]::StartNew()
        while (!$proc.HasExited -and $limit.Elapsed.TotalSeconds -lt 230) {
            if ((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -SimpleMatch -Pattern 'SR_GRID version=' -Quiet)) {
                $proc.Refresh()
                $module=@($proc.Modules | Where-Object ModuleName -eq 'UnrealEditor-SimReadyBrowser.dll')
                if ($module.Count -eq 1 -and $module[0].FileName -eq $candidate) {
                    $confirmed=$true
                    Write-Output "Live DLL matches installation $((Get-FileHash -LiteralPath $candidate).Hash)"
                    break
                }
            }
            Start-Sleep -Milliseconds 400
        }
        if (!$proc.WaitForExit(390000)) { throw 'Check the grid.log timeout in the test folder.' }
        if ($proc.ExitCode -ne 0) { throw "Editor exit $($proc.ExitCode)" }
        if (!$confirmed) { throw 'The running editor did not load the expected DLL path.' }
    } finally { $env:SIMREADY_CACHE=$prior }
    Select-String -LiteralPath $log -Pattern 'SR_GRID|SR_ICONS|SR_LAYOUT|LogSimReady: Verbose: Grid'|ForEach-Object Line
    $engineFlag=[int]$UseEnginePlugin.IsPresent
    $ko=[int]($Language -eq 'ko')
    $markers=@("SR_GRID version=$version engine=$engineFlag ko=$ko",'LogExit: Exiting.')
    if ($IconsOnly) {
        $markers+='SR_ICONS PASS entries=4 toolbar_click=1 tab=16 plugins=1'
        foreach ($name in 'editor','level','toolbar','tab','plugins','badge') {
            if ((Get-Item -LiteralPath "$root\Saved\icon-$name.png").Length -lt 150) { throw "Missing icon capture $name" }
        }
    } elseif ($BottomDock) {
        $markers+='SR_LAYOUT DOCK PASS'
        foreach ($image in 'dock','dock-drag') {
            if ((Get-Item -LiteralPath "$root\Saved\grid-$image.png").Length -lt 12000) { throw "Missing dock capture $image" }
        }
    } elseif ($WideLayout) {
        $images=@('wide','default')
        if ($Baseline016) {
            $markers+='SR_LAYOUT BASELINE'
        } else {
            $markers+='SR_LAYOUT PASS'
            $images+=@('drag','minimum','settings','details','vertical','restored','shallow','scrolled','filtered')
        }
        foreach ($image in $images) {
            if ((Get-Item -LiteralPath "$root\Saved\grid-$image.png").Length -lt 12000) { throw "Missing layout capture $image" }
        }
    } else {
        $markers+=@('SR_GRID first_picture','SR_GRID fill complete','SR_GRID PASS')
        foreach ($image in 'top','wheel','end','dense','large','exact','narrow','complete') {
            if ((Get-Item -LiteralPath "$root\Saved\grid-$image.png").Length -lt 12000) { throw "Missing capture $image" }
        }
    }
    foreach ($marker in $markers) {
        if (!(Select-String -LiteralPath $log -SimpleMatch -Quiet -Pattern $marker)) { throw "Missing $marker" }
    }
}
Invoke-SimReadyGridPass $log
if ($ReopenDock) {
    # Rerun only the just-created disposable project. Never accept a project path from the caller.
    $ini=Join-Path $root 'Saved\Config\WindowsEditor\EditorPerProjectUserSettings.ini'
    $saved=(Select-String -LiteralPath $log -Pattern 'SR_LAYOUT DOCK PASS .* saved=([0-9.]+)' | Select-Object -First 1)
    $disk=(Select-String -LiteralPath $ini -Pattern '^SidebarWidth=([0-9.]+)$' | Select-Object -First 1)
    if (!$saved -or !$disk) { throw 'Missing dock width at exit.' }
    $width=[double]$saved.Matches[0].Groups[1].Value
    if ([Math]::Abs([double]$disk.Matches[0].Groups[1].Value-$width) -gt 1) { throw 'Saved dock width did not reach disk.' }
    foreach ($image in 'dock','dock-drag') {
        Rename-Item -LiteralPath "$root\Saved\grid-$image.png" -NewName "grid-first-$image.png"
    }
    $again=Join-Path $root 'grid-reopen.log'
    Invoke-SimReadyGridPass $again
    $restored=(Select-String -LiteralPath $again -Pattern 'SR_LAYOUT dock tab=\S+ side=([0-9.]+)' | Select-Object -First 1)
    if (!$restored -or [Math]::Abs([double]$restored.Matches[0].Groups[1].Value-$width) -gt 1) {
        throw 'First dock width after reopening differs from the previous drag.'
    }
    Write-Output "SR_LAYOUT REOPEN PASS width=$width"
}
$files=@(Get-ChildItem "$cache" -Recurse -File)
if ($files | Where-Object {$_.Name -match '\.(usd[acz]?|mdl|zip|exr|jpe?g)(\.part)?$'}) { throw 'Unexpected model files' }
if ((Test-Path "$root\Content\SimReady") -or (Test-Path "$cache\unreal-v1\usd")) {throw 'Listing should never import or fetch models'}
if ((Test-Path "$root\Source") -or (Test-Path "$root\Binaries\Win64\UnrealEditor-$label.dll") -or
    ($UseEnginePlugin -and (Test-Path "$root\Plugins\SimReadyBrowser"))) { throw 'Unexpected project module or copy.' }
"PASS thumbnails=$(@($files|Where-Object Name -eq 'preview.png').Count) no model downloads or imports."
