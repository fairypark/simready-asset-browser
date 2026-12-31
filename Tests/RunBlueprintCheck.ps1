# Verify a trusted installed binary from a content-only project. No test plug-in or build tools required.
param(
    [Parameter(Mandatory=$true)][string]$InstallZip,
    [Parameter(Mandatory=$true)][ValidatePattern('^[0-9A-Fa-f]{64}$')][string]$ExpectedSHA256,
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.9\Engine',
    [string]$EngineLayout
)
$ErrorActionPreference='Stop'
$exe=Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
$lookup=if ($EngineLayout) { (Resolve-Path -LiteralPath $EngineLayout).Path } else { (Resolve-Path -LiteralPath $Engine).Path }
if ((Get-FileHash -LiteralPath "$lookup\Binaries\Win64\UnrealEditor.exe").Hash -ne (Get-FileHash -LiteralPath $exe).Hash) {
    throw 'Unexpected engine layout.'
}
$zip=(Resolve-Path -LiteralPath $InstallZip).Path
if ((Get-FileHash -LiteralPath $zip).Hash -ne $ExpectedSHA256) { throw 'Check the trusted SHA-256 first.' }
$shared=Join-Path $lookup 'Plugins\Marketplace'
$dll=Join-Path $shared 'SimReadyBrowser\Binaries\Win64\UnrealEditor-SimReadyBrowser.dll'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[IO.Compression.ZipFile]::OpenRead($zip)
try {
    if ($archive.Entries.Count -ne 20 -or !$archive.GetEntry('SimReadyBrowser/Binaries/Win64/UnrealEditor-SimReadyBrowser.dll') -or
        !$archive.GetEntry('SimReadyBrowser/Resources/SimReady.svg') -or !$archive.GetEntry('SimReadyBrowser/Resources/Icon128.png')) {
        throw 'Expected an installation archive.'
    }
    foreach ($entry in $archive.Entries) {
        if ($entry.FullName -cnotmatch '^SimReadyBrowser/[A-Za-z0-9/_.-]+$' -or $entry.FullName -match '\.\.|//') {
            throw 'Unexpected member path.'
        }
        $stream=$entry.Open()
        try { $hash=(Get-FileHash -InputStream $stream -Algorithm SHA256).Hash } finally { $stream.Dispose() }
        if ($hash -ne (Get-FileHash -LiteralPath (Join-Path $shared $entry.FullName)).Hash) {
            throw 'The shared installation differs from the ZIP.'
        }
    }
} finally { $archive.Dispose() }
$label='SRBlueprint'+[guid]::NewGuid().ToString('N').Substring(0,8)
$root=Join-Path $env:TEMP $label
if (Test-Path -LiteralPath $root) { throw 'New test folder required.' }
New-Item -ItemType Directory -Path "$root\Content\Python","$root\Config" | Out-Null
$project="$root\$label.uproject"
$log="$root\load.log"
@{FileVersion=3;EngineAssociation='5.9';Plugins=@(
    @{Name='SimReadyBrowser';Enabled=$true;TargetAllowList=@('Editor')},
    @{Name='Fab';Enabled=$false},@{Name='AIAssistant';Enabled=$false},
    @{Name='AllToolsets';Enabled=$false},@{Name='ModelContextProtocol';Enabled=$false}
)} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $project -Encoding ascii
@'
import unreal
import time
if unreal.Paths.get_base_filename(unreal.Paths.get_project_file_path()).startswith("SRBlueprint") and "SRCheckInstall" in unreal.SystemLibrary.get_command_line():
    started = time.monotonic()
    def inspect_install(_):
        if time.monotonic() - started < 6:
            return
        unreal.unregister_slate_post_tick_callback(handle)
        try:
            lib = unreal.SimReadyBakingLibrary
            if lib.static_class().get_path_name() != "/Script/SimReadyBrowser.SimReadyBakingLibrary":
                raise RuntimeError("Wrong library")
            if not callable(lib.configure_body) or not callable(lib.strip_usd_user_data):
                raise RuntimeError("Methods not callable")
            unreal.log("SR_BLUEPRINT PASS reflected plugin methods=2")
        finally:
            unreal.SystemLibrary.quit_editor()
    handle = unreal.register_slate_post_tick_callback(inspect_install)
'@ | Set-Content -LiteralPath "$root\Content\Python\init_unreal.py" -Encoding ascii
$options=@(('"'+$project+'"'),'/Engine/Maps/Entry','-SRCheckInstall','-unattended','-NoP4','-NoLiveCoding',
    '-NoAutoSave','-NoSaveConfig','-NoSound','-NoSplash','-NoRestoreOpenAssetTabs','-NoTraceServer',
    '-RenderOffscreen','-NullRHI','-NoBackgroundThrottle','-language=en','-seconds=120','-ExecCmds="t.MaxFPS 15"',
    ('-UserDir="'+$root+'"'),('-abslog="'+$log+'"'),
    '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
if ($EngineLayout) { $options+=('-basedir="'+$lookup+'\Binaries\Win64"') }
# Intentionally no -NoCompile flags. A missing binary should fail the check.
$old=$env:SIMREADY_CACHE
try {
    $env:SIMREADY_CACHE=$root+'-cache'
    $proc=Start-Process -FilePath $exe -ArgumentList $options -WindowStyle Hidden -PassThru
    Write-Output "Blueprint lab $root"
    $live=$false
    $time=[Diagnostics.Stopwatch]::StartNew()
    while (!$proc.HasExited -and $time.Elapsed.TotalSeconds -lt 135) {
        if ((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -SimpleMatch -Pattern 'Engine is initialized' -Quiet)) {
            $proc.Refresh()
            $module=@($proc.Modules|Where-Object ModuleName -eq 'UnrealEditor-SimReadyBrowser.dll')
            if ($module.Count -eq 1 -and $module[0].FileName -eq $dll) {
                Write-Output "Live shared DLL $((Get-FileHash -LiteralPath $dll).Hash)"
                $live=$true
                break
            }
        }
        Start-Sleep -Milliseconds 350
    }
    if (!$proc.WaitForExit(160000)) { throw 'Check the test process and load.log.' }
    if ($proc.ExitCode -ne 0 -or !$live) { throw 'Unexpected process result or module path.' }
} finally { $env:SIMREADY_CACHE=$old }
foreach ($marker in 'Mounting Engine plugin SimReadyBrowser','SR_BLUEPRINT PASS reflected plugin methods=2','LogExit: Exiting.') {
    if (!(Select-String -LiteralPath $log -Pattern $marker -SimpleMatch -Quiet)) { throw "Missing $marker" }
}
if ((Test-Path "$root\Plugins\SimReadyBrowser") -or (Test-Path "$root\Source") -or
    (Test-Path "$root\Binaries\Win64\UnrealEditor-$label.dll") -or
    (Select-String -LiteralPath $log -Pattern 'Running UnrealBuildTool|Running: .+UnrealBuildTool\.dll|Running AutomationTool|LogPython: Error:|Missing or incompatible module' -Quiet)) {
    throw 'Unexpected compilation, module error, or project plug-in.'
}
"PASS Blueprint project, shared editor DLL, reflected methods=2, no project C++ or test plugin."
