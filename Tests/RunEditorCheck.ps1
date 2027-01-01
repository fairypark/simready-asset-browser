# Run from the source tree. Only creates disposable projects with a random suffix.
param(
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.9\Engine',
    [string]$FixturePackage,
    [string]$InstallZip,
    [string]$EngineLayout,
    [switch]$UseEnginePlugin,
    [switch]$WithoutFabAndMcp,
    [switch]$VerifyDrag,
    [switch]$RemoteDrag,
    [switch]$ManualDrag,
    [switch]$GamePhysics,
    [switch]$BoxSample,
    [string]$AdvisorBoxCache,
    [switch]$InteractiveActions,
    [ValidateSet('ko','en')][string]$Language = 'en'
)
$ErrorActionPreference = 'Stop'
$explicitLanguage = $PSBoundParameters.ContainsKey('Language')
if ($BoxSample) {
    if ($AdvisorBoxCache -or $InteractiveActions -or $ManualDrag) { throw 'Use BoxSample for an independent offscreen import.' }
    $RemoteDrag = $true
}
if ($ManualDrag -and !$RemoteDrag -and !$VerifyDrag) { throw 'Choose -RemoteDrag or -VerifyDrag for -ManualDrag' }
if ($RemoteDrag -and $VerifyDrag) { throw 'Choose only one drag mode.' }
if ($GamePhysics -and ($InteractiveActions -or $ManualDrag)) { throw 'The GamePhysics test drives Slate offscreen.' }
function Get-AdvisorSnapshot([string]$Path) {
    foreach ($name in 'assets','meta','catalog') {
        $root = Join-Path $Path $name
        Get-ChildItem -LiteralPath $root -Recurse -File | Sort-Object FullName | ForEach-Object {
            "$($_.FullName) $($_.LastWriteTimeUtc.Ticks) $((Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash)"
        }
    }
}
if ($AdvisorBoxCache) {
    $AdvisorBoxCache = (Resolve-Path -LiteralPath $AdvisorBoxCache).Path
    if ((Split-Path $AdvisorBoxCache) -ne [IO.Path]::GetFullPath($env:TEMP).TrimEnd('\') -or
        (Split-Path $AdvisorBoxCache -Leaf) -notmatch '^SRInterop[a-z0-9-]+$' -or
        (Test-Path "$AdvisorBoxCache\unreal-v1") -or $InteractiveActions -or $VerifyDrag) {
        throw 'Use a fresh TEMP\SRInterop* test cache populated only by Advisor.'
    }
    $box = Join-Path $AdvisorBoxCache 'assets\nvidia\simready-assets\653d91e182011f357cf1644013cc94ddf194d349\box_cardboard_a01'
    $files = @(Get-ChildItem -LiteralPath $box -File -Recurse)
    if ($files.Count -ne 24) { throw 'Expected the verified 24-file box fixture.' }
    $RemoteDrag = $true
    $Language = 'en'
    $before = @(Get-AdvisorSnapshot $AdvisorBoxCache)
}
function Start-LabEditor([string[]]$Arguments, [bool]$Interactive) {
    # Default to English only for automation. A manual window keeps the user's language.
    if (!$Interactive -or $explicitLanguage) { $Arguments += "-language=$Language" }
    $Arguments += @('-NoSaveConfig', ('-UserDir="' + $lab + '"'),
                    ('-EditorLayoutIni="' + $lab + '\Config\' + $name + '.ini"'))
    if ($Interactive) {
        $Arguments = @($Arguments | Where-Object { $_ -notin '-SRSlateDrag','-unattended','-RenderOffscreen','-SRCancelAndRetry' })
        return Start-Process -FilePath "$Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $Arguments -PassThru
    }
    return Start-Process -FilePath "$Engine\Binaries\Win64\UnrealEditor.exe" -WindowStyle Hidden -ArgumentList $Arguments -PassThru
}
function Assert-LabLanguage([string]$Log, [bool]$Interactive = $false) {
    if ($Interactive -and !$explicitLanguage) { return }
    if (!(Select-String -LiteralPath $Log -SimpleMatch -Pattern "SR_CHECK language=$Language" -Quiet)) {
        throw "Expected editor language $Language. Inspect $Log."
    }
}
$source = Split-Path $PSScriptRoot
$version = (Get-Content "$source\SimReadyBrowser\SimReadyBrowser.uplugin" -Raw | ConvertFrom-Json).VersionName
$zip = Join-Path $source "dist\SimReadyBrowser-$version-UE5.9-Win64.zip"
if ($InstallZip) { $zip = (Resolve-Path -LiteralPath $InstallZip).Path }
if (!(Test-Path -LiteralPath $zip)) { throw 'Build the plugin ZIP first (README.md).' }
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    $required = @(
        'SimReadyBrowser.uplugin', 'LICENSE', 'CHANGELOG.md','BINARY-TERMS.md','INSTALL.md',
        'Source/SimReadyBrowser/Private/BrowserGrid.h',
        'Resources/SimReady.svg','Resources/Icon128.png',
        'Binaries/Win64/UnrealEditor-SimReadyBrowser.dll', 'Binaries/Win64/UnrealEditor.modules',
        'Binaries/Win64/UnrealEditor.uclasses', 'Resources/provider.py', 'Resources/import_asset.py',
        'Resources/game_assets.py','Source/SimReadyBrowser/Private/SimReadyBakingLibrary.h',
        'Source/SimReadyBrowser/Private/SimReadyBakingLibrary.cpp',
        'Source/SimReadyBrowser/SimReadyBrowser.Build.cs', 'Source/SimReadyBrowser/Private/BrowserText.h',
        'Source/SimReadyBrowser/Private/Provider.h', 'Source/SimReadyBrowser/Private/SimReadyBrowser.cpp'
    ) | ForEach-Object { "SimReadyBrowser/$_" }
    if ($archive.Entries.Count -ne $required.Count -or (Compare-Object $required $archive.Entries.FullName -CaseSensitive)) {
        throw 'Unexpected file list. Select the install ZIP produced by this release.'
    }
    $lookup=$Engine
    if ($EngineLayout) {
        $lookup=(Resolve-Path -LiteralPath $EngineLayout).Path
        if (!$UseEnginePlugin -or $ManualDrag -or $InteractiveActions -or
            (Get-FileHash "$lookup\Binaries\Win64\UnrealEditor.exe").Hash -ne
            (Get-FileHash "$Engine\Binaries\Win64\UnrealEditor.exe").Hash) { throw 'Expected a matching test installation.' }
    }
    $enginePlugin = Join-Path $lookup 'Plugins\Marketplace\SimReadyBrowser'
    if ($UseEnginePlugin) {
        foreach ($entry in $archive.Entries) {
            $installed = Join-Path "$lookup\Plugins\Marketplace" $entry.FullName
            $stream = $entry.Open()
            try { $expectedHash = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
            finally { $stream.Dispose() }
            if ((Get-FileHash -LiteralPath $installed -Algorithm SHA256).Hash -ne $expectedHash) {
                throw 'The engine installation differs from the specified ZIP.'
            }
        }
    } elseif (Test-Path -LiteralPath "$enginePlugin\SimReadyBrowser.uplugin") {
        throw 'Use -UseEnginePlugin to test the shared installation without a duplicate project plugin.'
    }
} finally { $archive.Dispose() }
Write-Output "Install ZIP SHA-256 $((Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash)"
$id = [guid]::NewGuid().ToString('N').Substring(0,8)
$name = "SR59UI$id"
$lab = Join-Path $env:TEMP $name
if (!$FixturePackage) {
    $FixturePackage = Join-Path $env:TEMP "SRCheck$id"
    & "$Engine\Build\BatchFiles\RunUAT.bat" BuildPlugin "-Plugin=$PSScriptRoot\SRBrowserCheck\SRBrowserCheck.uplugin" "-Package=$FixturePackage" -TargetPlatforms=Win64 -NoTargetPlatforms -NoP4 -UTF8Output
    if ($LASTEXITCODE -ne 0) { throw 'Test fixture build failed' }
}
foreach ($expected in 'SRBrowserCheck.uplugin','Binaries\Win64\UnrealEditor-SRBrowserCheck.dll','Binaries\Win64\UnrealEditor.modules') {
    if (!(Test-Path -LiteralPath (Join-Path $FixturePackage $expected) -PathType Leaf)) {
        throw 'Use the built SRBrowserCheck directory for -FixturePackage, or omit it to build a new fixture.'
    }
}
if (Test-Path -LiteralPath $lab) { throw 'Lab already exists' }
New-Item -ItemType Directory -Path $lab,"$lab\Content\Python","$lab\Config","$lab\Plugins" | Out-Null
$project = "$lab\$name.uproject"
$plugins = @(
    @{Name='SimReadyBrowser'; Enabled=$true; SupportedTargetPlatforms=@('Win64')},
    @{Name='SRBrowserCheck'; Enabled=$true}
)
if ($WithoutFabAndMcp) {
    # UE 5.9 may re-enable MCP dependencies via its default assistant and toolsets.
    foreach ($optional in 'Fab','AIAssistant','AllToolsets','ModelContextProtocol','MCPClientToolset') {
        $plugins += @{Name=$optional; Enabled=$false}
    }
}
@{FileVersion=3; EngineAssociation='5.9'; Plugins=$plugins} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $project -Encoding ascii
Copy-Item -LiteralPath $FixturePackage -Destination "$lab\Plugins\SRBrowserCheck" -Recurse
if (!$UseEnginePlugin) { Expand-Archive -LiteralPath $zip -DestinationPath "$lab\Plugins" }
Copy-Item -LiteralPath "$PSScriptRoot\observe_editor.py" -Destination "$lab\Content\Python\init_unreal.py"
$previous = $env:SIMREADY_CACHE
try {
    $env:SIMREADY_CACHE = Join-Path $env:TEMP "SRC$id"
    if ($AdvisorBoxCache) { $env:SIMREADY_CACHE = $AdvisorBoxCache }
    $argsList = @("`"$project`"",'/Engine/Maps/Templates/Template_Default','-SRBrowserCheck','-unattended','-NoP4','-NoSplash','-NoLiveCoding','-NoSound','-RenderOffscreen','-windowed','-NoBackgroundThrottle','-NoRestoreOpenAssetTabs','-ResX=1500','-ResY=960',"-abslog=`"$lab\ui.log`"")
    if ($EngineLayout) { $argsList+=('-basedir="' + $lookup + '\Binaries\Win64"') }
    if (!$ManualDrag -and !$InteractiveActions) {
        $argsList+=@('-NoCompile','-NoCompileEditor','-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
    }
    if ($RemoteDrag) {
        $argsList = @($argsList | Where-Object { $_ -ne '-SRBrowserCheck' })
        $argsList += @('-SRWatchDrag','-SRSlateDrag','-SRRemote')
        if ($AdvisorBoxCache -or $BoxSample) { $argsList += '-SRBox' } else { $argsList += '-SRCancelAndRetry' }
    }
    $manualFirstPass = $ManualDrag -and $RemoteDrag
    $editor = Start-LabEditor $argsList $manualFirstPass
    Write-Output "Lab $lab"
    Write-Output "Test cache $env:SIMREADY_CACHE"
    if (!$editor.WaitForExit(480000)) { throw 'Timeout. Check the disposable editor log. Process was left running.' }
    $pass = if ($RemoteDrag) { 'SR_DRAG PASS' } else { 'SR_CHECK PASS' }
    if ($editor.ExitCode -ne 0 -or !(Select-String -Path "$lab\ui.log" -Pattern $pass -Quiet)) { throw 'Check ui.log in the new lab' }
    if ($UseEnginePlugin -and ((Test-Path -LiteralPath "$lab\Plugins\SimReadyBrowser") -or
        !(Select-String -Path "$lab\ui.log" -Pattern 'Mounting Engine plugin SimReadyBrowser\s*$' -Quiet))) {
        throw 'The shared engine plugin was not loaded.'
    }
    Assert-LabLanguage "$lab\ui.log" $manualFirstPass
    if ($WithoutFabAndMcp -and (Select-String -Path "$lab\ui.log" -Pattern 'Mounting .*plugin (Fab|AIAssistant|AllToolsets|ModelContextProtocol|MCPClientToolset)\s*$' -Quiet)) {
        throw 'A disabled optional plugin was mounted.'
    }
    if ($RemoteDrag -and !(Select-String -Path "$lab\ui.log" -Pattern 'Remote drop queued pixel=' -Quiet)) { throw 'Missing remote drag' }
    if ($RemoteDrag -and !$ManualDrag -and !$AdvisorBoxCache -and !$BoxSample -and !(Select-String -Path "$lab\ui.log" -Pattern 'cancel verified actor_count=0 imported=0' -Quiet)) { throw 'Missing cancellation check' }
    if ($AdvisorBoxCache) {
        $after = @(Get-AdvisorSnapshot $AdvisorBoxCache)
        if (Compare-Object $before $after) { throw 'Advisor source changed' }
        if (!(Select-String -Path "$lab\ui.log" -Pattern '0 files fetched.*0 reused.*24 local copies' -Quiet)) { throw 'Expected zero payload transfers' }
        Write-Output "Advisor files unchanged (SHA-256 and timestamp) $($after.Count)"
    }
    if ((Get-ChildItem -Path "$lab\Content\SimReady" -Filter '*.uasset' -File -Recurse).Count -ne 6) { throw 'Unexpected asset count. Inspect the pinned version.' }
    if (!(Test-Path "$lab\Saved\Screenshots\WindowsEditor\SR59Placement.png")) { throw 'Missing viewport screenshot' }
    if ($VerifyDrag -and !$RemoteDrag) {
        Move-Item -LiteralPath "$lab\Saved\Screenshots\WindowsEditor\SR59Placement.png" -Destination "$lab\Saved\button-placement.png"
        $dragArgs = @($argsList | Where-Object { $_ -ne '-SRBrowserCheck' -and $_ -notlike '-abslog=*' })
        $dragArgs += @('-SRWatchDrag','-SRSlateDrag',"-abslog=`"$lab\drag.log`"")
        $editor = Start-LabEditor $dragArgs ([bool]$ManualDrag)
        if (!$editor.WaitForExit(480000)) { throw 'Drag timeout. Check drag.log. Process was left running.' }
        if ($editor.ExitCode -ne 0 -or !(Select-String -Path "$lab\drag.log" -Pattern 'SR_DRAG PASS' -Quiet)) { throw 'Check drag.log in the new lab' }
        Assert-LabLanguage "$lab\drag.log" ([bool]$ManualDrag)
        foreach ($file in 'drag-before.png','drag-after.png','drag-undo.png','drag-redo.png','Screenshots\WindowsEditor\SR59Placement.png') {
            if (!(Test-Path -LiteralPath "$lab\Saved\$file")) { throw "Missing $file" }
        }
    }
    if ($GamePhysics) {
        $staticReceipt = Get-ChildItem "$lab\Content\SimReady" -File -Recurse -Filter Attribution.json
        if ((Get-Content -LiteralPath $staticReceipt.FullName -Raw -Encoding utf8 | ConvertFrom-Json).usd_tags_removed -ne 6) {
            throw 'The expected USD metadata was not removed from the six new static assets.'
        }
        $physicsArgs = @($argsList | Where-Object { $_ -notin '-SRBrowserCheck','-SRWatchDrag','-SRSlateDrag','-SRRemote','-SRCancelAndRetry' -and $_ -notlike '-abslog=*' })
        $physicsArgs += @('-SRWatchDrag','-SRGamePhysics','-SRSlateDrag',"-abslog=`"$lab\physics.log`"")
        $staticFiles = @(Get-ChildItem "$lab\Content\SimReady" -File -Recurse | Get-FileHash -Algorithm SHA256)
        $editor = Start-LabEditor $physicsArgs $false
        if (!$editor.WaitForExit(240000) -or $editor.ExitCode -ne 0) { throw 'Inspect physics.log in the test project.' }
        Assert-LabLanguage "$lab\physics.log"
        foreach ($marker in 'SR_PHYSICS build requested','SR_PHYSICS ready actor_count=0','SR_PHYSICS blueprint=','movable=1 simulate=1','SR_DRAG PASS 0->1->0->1->0') {
            if (!(Select-String -LiteralPath "$lab\physics.log" -Pattern $marker -SimpleMatch -Quiet)) { throw "Missing game physics check $marker" }
        }
        foreach ($original in $staticFiles) {
            if ($original.Hash -ne (Get-FileHash -LiteralPath $original.Path).Hash) { throw 'A static asset changed.' }
        }
        $gameFiles = @(Get-ChildItem "$lab\Content\SimReady" -File -Recurse | Where-Object { $_.FullName.Contains('\GameReady\') })
        if (($gameFiles | Where-Object Extension -eq '.uasset').Count -ne 7 -or $gameFiles.Count -ne 8) {
            throw 'Expected seven native assets and one attribution record.'
        }
        foreach ($file in 'physics-before.png','physics-ready.png','drag-after.png','drag-undo.png','drag-redo.png') {
            if (!(Test-Path -LiteralPath "$lab\Saved\$file")) { throw "Missing physics evidence $file" }
        }
        if ($AdvisorBoxCache -and (Compare-Object $before @(Get-AdvisorSnapshot $AdvisorBoxCache))) {
            throw 'The game physics path modified Advisor files.'
        }
        Write-Output 'Physics variant: 7 native assets, static source hashes unchanged, Blueprint drop and undo/redo passed.'
    }
    if ($InteractiveActions) {
        # Compare actual user paste events with a separate oracle built from the public receipt.
        $receipt = @(Get-ChildItem "$lab\Content\SimReady" -Filter Attribution.json -File -Recurse)
        if ($receipt.Count -ne 1) { throw 'Expected one receipt' }
        $record = Get-Content -LiteralPath $receipt[0].FullName -Raw -Encoding utf8 | ConvertFrom-Json
        if ($record.pin -notmatch '^nvidia/simready-assets/tape_clear_a01@([0-9a-f]{40})$') { throw 'Unexpected tape pin' }
        $rev = $Matches[1]
        $credit = @(
            "tape_clear_a01 $([char]0x2014) NVIDIA / $($record.author)"
            $record.pin
            "https://huggingface.co/datasets/nvidia/simready-assets/blob/$rev/tape_clear_a01/com.nvidia.simready.packaging.json"
            "$($record.license) $($record.license_url)"
            $record.changes
        ) -join "`n"
        [IO.File]::WriteAllText("$lab\Saved\SRExpected.txt",$credit,[Text.UTF8Encoding]::new($false))
        $interactive = @("`"$project`"",'/Engine/Maps/Templates/Template_Default','-SRActions','-NoP4','-NoSplash','-NoLiveCoding','-NoSound','-NoBackgroundThrottle','-NoRestoreOpenAssetTabs',"-abslog=`"$lab\actions.log`"")
        $editor = Start-LabEditor $interactive $true
        Write-Output "Interactive editor $($editor.Id) in $name"
        if (!$editor.WaitForExit(975000)) { throw 'Inspect the interactive editor. It was left running.' }
        if ($editor.ExitCode -ne 0 -or !(Select-String -Path "$lab\actions.log" -Pattern 'SR_ACTION end verified_pastes=2 actors=0' -Quiet)) { throw 'Check actions.log' }
        Assert-LabLanguage "$lab\actions.log" $true
        foreach ($check in 'context source contains expected revision','paste=1 exact_match=1','paste=2 exact_match=1','cache metrics visible') {
            if (!(Select-String -Path "$lab\actions.log" -Pattern "SR_ACTION $check" -SimpleMatch -Quiet)) {
                throw "Missing UI check: $check"
            }
        }
        foreach ($file in 'context-menu.png','paste-1.png','paste-2.png','cache-panel.png') {
            if (!(Test-Path -LiteralPath "$lab\Saved\$file")) { throw "Missing $file" }
        }
    }
    Write-Output 'PASS'
} finally {
    $env:SIMREADY_CACHE = $previous
}
