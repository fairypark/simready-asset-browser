# Read-only catalog check. Does not enable plugins in a project or load its startup map.
param(
    [Parameter(Mandatory=$true)][string]$Project,
    [Parameter(Mandatory=$true)][string]$FixturePackage,
    [string]$Engine = 'C:\Program Files\Epic Games\UE_5.9\Engine',
    [ValidateSet('ko','en')][string]$Language = 'en'
)
$ErrorActionPreference = 'Stop'
$Project = (Resolve-Path -LiteralPath $Project).Path
$FixturePackage = (Resolve-Path -LiteralPath $FixturePackage).Path
$fixture = Join-Path $FixturePackage 'SRBrowserCheck.uplugin'
$editor = Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
$base = Split-Path $Project
if ([IO.Path]::GetExtension($Project) -ne '.uproject' -or
    !(Test-Path -LiteralPath "$Engine\Plugins\Marketplace\SimReadyBrowser\SimReadyBrowser.uplugin") -or
    (Test-Path -LiteralPath "$base\Plugins\SimReadyBrowser") -or
    !(Test-Path -LiteralPath $fixture) -or
    !(Test-Path -LiteralPath "$FixturePackage\Binaries\Win64\UnrealEditor-SRBrowserCheck.dll")) {
    throw 'Expected the shared engine installation, project and external test fixture.'
}
$before = (Get-FileHash -LiteralPath $Project).Hash
$config = Get-Content -LiteralPath $Project -Raw -Encoding utf8 | ConvertFrom-Json
$enabled = @($config.Plugins | Where-Object { $_.Name -eq 'SimReadyBrowser' -and $_.Enabled })
if ($enabled.Count -ne 1 -or $config.EngineAssociation -ne '5.9') {
    throw 'Select an existing UE 5.9 project that has SimReadyBrowser enabled.'
}
$label = 'SRCatalog'+[guid]::NewGuid().ToString('N').Substring(0,8)
$root = Join-Path $env:TEMP $label
if (Test-Path -LiteralPath $root) { throw 'Unexpected temporary directory collision.' }
New-Item -ItemType Directory -Path "$root\Saved","$root\Config" |Out-Null
$log = "$root\catalog.log"
$options = @(('"' + $Project + '"'), '/Engine/Maps/Entry', ('-UserDir="' + $root + '"'),
             "-language=$Language", ('-EditorLayoutIni="' + $root + '\Config\' + $label + '.ini"'),
             ('-PLUGIN="' + $fixture + '"'), '-EnablePlugins=SRBrowserCheck','-SRCatalogOnly',
             '-NoAssetRegistryCacheWrite','-NoSaveConfig','-unattended','-NoP4','-NoSplash',
             '-NoLiveCoding','-NoSound','-RenderOffscreen','-windowed','-NoRestoreOpenAssetTabs',
             '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False,[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServerExternallyManaged=False',
             '-NoTraceServer','-NoVSync','-NoAutoSave','-NoBackgroundThrottle',
             '-ResX=1320','-ResY=830','-seconds=155','-ExecCmds="t.MaxFPS 15"',
             ('-abslog="' + $log + '"'))
$previous = $env:SIMREADY_CACHE
try {
    $env:SIMREADY_CACHE = Join-Path $root 'Cache'
    Write-Output "Catalog lab $root"
    $child = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
    Write-Output "Isolated editor $($child.Id)"
    if (!$child.WaitForExit(280000)) { throw 'Timeout. Inspect only the new editor and catalog.log.' }
    if ($child.ExitCode -ne 0) { throw "Editor exit $($child.ExitCode). Inspect catalog.log." }
    $ko = [int]($Language -eq 'ko')
    foreach ($evidence in 'Mounting Engine plugin SimReadyBrowser',"SR_CATALOG isolated=1 ko=$ko",
              'SR_CATALOG slate_button=1 opened=1','engine=1 toolbar=1 menu=1 tab=1 usd=1 python=1',
              'SR_CATALOG result=tape_clear_a01 license=CC-BY-4.0',
              'SR_CATALOG result=box_cardboard_a01 license=CC-BY-4.0','SR_CATALOG PASS searches=2',
              'LogExit: Exiting.') {
        if (!(Select-String -LiteralPath $log -Pattern $evidence -SimpleMatch -Quiet)) {
            throw "Check catalog.log. Missing $evidence"
        }
    }
    foreach ($name in 'initial','tape','box') {
        if ((Get-Item -LiteralPath "$root\Saved\catalog-$name.png").Length -lt 8000) { throw "Check $name image." }
    }
    if ($before -ne (Get-FileHash -LiteralPath $Project).Hash) { throw 'Project descriptor changed during test.' }
    if (Get-ChildItem -LiteralPath "$root\Cache" -File -Recurse | Where-Object { $_.Extension -match '^\.(usd[acz]?|mdl|zip)$' }) {
        throw 'Unexpected model payload from a catalog-only check.'
    }
    Select-String -LiteralPath $log -Pattern 'SR_CATALOG' | ForEach-Object Line
    Write-Output 'PASS shared plugin, catalog only.'
} finally {
    $env:SIMREADY_CACHE = $previous
}
