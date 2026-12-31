# Prepare only a new, isolated game. The source project is never edited or used by the cooker.
param(
    [string]$InstallZip,
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.9\Engine',
    [Parameter(Mandatory=$true)][ValidateCount(1,2)][string[]]$Lab,
    [switch]$EnableUsdCore,
    [switch]$GameReadyOnly,
    [switch]$NoBrowser
)
$ErrorActionPreference='Stop'
$base=Join-Path $env:TEMP ('SRPlay'+[guid]::NewGuid().ToString('N').Substring(0,8))
if(Test-Path -LiteralPath $base){ throw 'Unexpected temp directory collision.' }
New-Item -ItemType Directory -Path "$base\Content\SimReady","$base\Reports" |Out-Null
foreach ($id in $Lab) {
    if ($id -notmatch '^SR(59UI|59Offline|Play)[a-f0-9]{8}$') { throw 'Use the name of the scratch project.' }
    $source=Join-Path $env:TEMP "$id\Content\SimReady"
    foreach($file in Get-ChildItem -LiteralPath $source -File -Recurse){
        $relative=$file.FullName.Substring($source.Length+1)
        if ($relative.Contains('\GameReady\') -ne $GameReadyOnly.IsPresent) {continue}
        if ($relative -notmatch '^(box_cardboard_a01|tape_clear_a01)_[0-9a-f]{24}\\[a-zA-Z0-9._\\]+$' -or $relative.Contains('..') -or
            ($file.Extension -ne '.uasset' -and $file.Name -ne 'Attribution.json')) { throw 'Unexpected test file.' }
        $copy=Join-Path "$base\Content\SimReady" $relative
        if (Test-Path -LiteralPath $copy) { throw 'Repeated test file.' }
        New-Item -ItemType Directory -Path (Split-Path $copy) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $copy
    }
}
if(@(Get-ChildItem -LiteralPath "$base\Content\SimReady" -Recurse -Filter Attribution.json).Count -ne 2) {
    throw 'Expected both sample assets.'
}
Copy-Item -LiteralPath "$PSScriptRoot\CookProbe\Source","$PSScriptRoot\CookProbe\Config" -Destination $base -Recurse
$plugins=@(@{Name='PythonScriptPlugin';Enabled=$true;TargetAllowList=@('Editor')},
    @{Name='EditorScriptingUtilities';Enabled=$true;TargetAllowList=@('Editor')},
    @{Name='ACLPlugin';Enabled=$true})
foreach ($helper in 'SequencerScripting','Cascade','AssetManagerEditor','DataValidation','ContentBrowserAssetDataSource') {
    $plugins+=@{Name=$helper;Enabled=$true;TargetAllowList=@('Editor')}
}
if(!$NoBrowser){
    if(!$InstallZip){throw 'Select the built plugin ZIP.'}
    $shared = Test-Path -LiteralPath "$Engine\Plugins\Marketplace\SimReadyBrowser\SimReadyBrowser.uplugin"
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $InstallZip).Path)
    try {
        if (!$zip.GetEntry('SimReadyBrowser/SimReadyBrowser.uplugin')) { throw 'Select an install ZIP.' }
        foreach($file in $zip.Entries) {
            if ($file.FullName -notmatch '^SimReadyBrowser/[a-z0-9._/-]+$' -or $file.FullName.Contains('..')) { throw 'Unexpected package entry.' }
            if ($shared) {
                $stream = $file.Open()
                try { $expected = (Get-FileHash -InputStream $stream -Algorithm SHA256).Hash }
                finally { $stream.Dispose() }
                $installed = Join-Path "$Engine\Plugins\Marketplace" $file.FullName
                if ((Get-FileHash -LiteralPath $installed).Hash -ne $expected) {
                    throw 'Shared plugin differs from the static test ZIP.'
                }
            }
        }
    } finally {$zip.Dispose()}
    if (!$shared) { Expand-Archive -LiteralPath $InstallZip -DestinationPath "$base\Plugins" }
    $plugins+=@{Name='SimReadyBrowser';Enabled=$true;TargetAllowList=@('Editor')}
}
if($EnableUsdCore){ $plugins+=@{Name='USDCore';Enabled=$true} }
foreach ($extra in 'Fab','AIAssistant','AllToolsets','ModelContextProtocol','MCPClientToolset',
                   'TcpMessaging','UdpMessaging','MessagingDebugger','MessagingInsights') {
    $plugins+=@{Name=$extra; Enabled=$false}
}
# Default engine plugins such as RigVM can re-enable GameplayInsights ->
# UdpMessaging. Only this generated test project uses an explicit allowlist.
@{FileVersion=3;EngineAssociation='5.9';DisableEnginePluginsByDefault=$true;Modules=@(
    @{Name='SRProbe';Type='Runtime';LoadingPhase='Default';TargetAllowList=@('Game')});Plugins=$plugins} |
    ConvertTo-Json -Depth 6|Set-Content -LiteralPath "$base\SRProbe.uproject" -Encoding ascii
Write-Output $base
