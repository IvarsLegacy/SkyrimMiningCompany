# Skyrim Mining Company 2.0 - builds the release archive (mod-manager layout: the archive root is Data).
# Output: dist\release\SkyrimMiningCompany-<version>.zip. Reads only; nothing in the game folder is changed.
param([string]$Version = '2.3.0', [switch]$NoTrade)   # -NoTrade: core only, without the Trade & Achievements add-on

$ErrorActionPreference = 'Stop'
$proj = Split-Path $PSScriptRoot -Parent
$data = 'C:\Steam\steamapps\common\Skyrim Special Edition\Data'
$stage = "$proj\dist\release\stage"
$zip = "$proj\dist\release\SkyrimMiningCompany-$Version.zip"

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
New-Item -ItemType Directory -Force $stage | Out-Null

function Put([string]$src, [string]$dst) {
    if (-not (Test-Path $src)) { throw "missing: $src" }
    $t = Join-Path $stage $dst
    New-Item -ItemType Directory -Force (Split-Path $t) | Out-Null
    Copy-Item $src $t -Force
}

# core
Put "$proj\build\windows\x64\release\SkyrimMiningCompany.dll" 'SKSE\Plugins\SkyrimMiningCompany.dll'
Put "$proj\dist\SkyrimMiningCompany.ini" 'SKSE\Plugins\SkyrimMiningCompany.ini'
$atlas = if ($NoTrade) { "$proj\dist\atlas\notrade" } else { "$proj\dist\atlas" }   # core-only build: guide without the Trade articles
Put "$atlas\lenceviox-skyrim-mining-company.json" 'SKSE\Plugins\SkyrimTutorials\Packs\lenceviox-skyrim-mining-company.json'   # Mod Atlas information pack (optional to read in game)
Put "$proj\view\SkyrimMiningCompany\company.html" 'PrismaUI\views\SkyrimMiningCompany\company.html'
foreach ($p in Get-ChildItem "$proj\view\SkyrimMiningCompany\icons\*.png") { if ($NoTrade -and $p.Name -notmatch '^(ore|ingot)_') { continue }; Put $p.FullName "PrismaUI\views\SkyrimMiningCompany\icons\$($p.Name)" }
Put "$proj\dist\SMC.esp" 'SMC.esp'
if (-not $NoTrade) { Put "$proj\dist\SMC_Trade.esp" 'SMC_Trade.esp' }   # optional add-on Trade & Achievements (tools\TradeBuilder)

# scripts: the 2.0 replacements + the one original script the ESP still needs unchanged
foreach ($p in Get-ChildItem "$proj\build\scripts\*.pex") { if ($NoTrade -and $p.BaseName -eq 'SMC_TradeStation') { continue }; Put $p.FullName "Scripts\$($p.Name)" }
foreach ($p in Get-ChildItem "$proj\scripts\source\*.psc") { if ($NoTrade -and $p.BaseName -eq 'SMC_TradeStation') { continue }; Put $p.FullName "Source\Scripts\$($p.Name)" }
Put "$data\Scripts\EE_TeleportToCompany.pex" 'Scripts\EE_TeleportToCompany.pex'
if (Test-Path "$data\Source\Scripts\EE_TeleportToCompany.psc") { Put "$data\Source\Scripts\EE_TeleportToCompany.psc" 'Source\Scripts\EE_TeleportToCompany.psc' }

# FaceGen under the ESL ids (tools\facegen.py)
foreach ($p in Get-ChildItem "$proj\dist\facegen" -Recurse -File) { Put $p.FullName $p.FullName.Substring("$proj\dist\facegen\".Length) }

# own meshes and textures of the original mod
foreach ($p in Get-ChildItem "$data\meshes\thesmc\*.nif") { Put $p.FullName "meshes\thesmc\$($p.Name)" }
foreach ($p in Get-ChildItem "$data\textures\thesmc\*.dds") { Put $p.FullName "textures\thesmc\$($p.Name)" }
foreach ($n in "T67GoldCoin.dds","T67GoldCoin_n.dds") { Put "$data\textures\oaristys\Treasures\$n" "textures\oaristys\Treasures\$n" }   # gold coin texture used by the gold pots/barrels (Oaristys resource)

# readme
Put "$proj\docs\release\README.txt" 'SkyrimMiningCompany - README.txt'
Put "$proj\LICENSE.txt" 'LICENSE.txt'   # full GPL-3.0 text (the DLL is built with CommonLibSSE-NG, GPL-3.0)

if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path "$stage\*" -DestinationPath $zip
$n = (Get-ChildItem $stage -Recurse -File).Count
"packed $n files -> $zip ($([math]::Round((Get-Item $zip).Length / 1MB, 2)) MB)"
