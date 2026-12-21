param(
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$Updater
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$stage = Join-Path $root 'native\build\windows-package'
$editor = Join-Path $stage 'voges_click.exe'
$helper = Join-Path $stage 'updater'

if (Test-Path $stage) { throw "Use a clean staging folder at $stage" }
New-Item -ItemType Directory -Path $stage | Out-Null
Copy-Item "$root\native\build\release\src\app\voges_click.exe" $editor
Copy-Item -Recurse $Updater $helper
& "$env:CMAKE_PREFIX_PATH\bin\windeployqt.exe" --release --no-translations --no-compiler-runtime $editor
if ($LASTEXITCODE -ne 0) { throw 'Qt deployment failed' }
foreach ($plugin in 'qjpeg','qgif','qico','qtiff','qwebp') {
    if (-not (Test-Path "$stage\imageformats\$plugin.dll")) { throw "Missing $plugin" }
}
foreach ($dll in 'msvcp140.dll','msvcp140_1.dll','msvcp140_2.dll','vcruntime140.dll','vcruntime140_1.dll') {
    Copy-Item "$env:SystemRoot\System32\$dll" $stage
    Copy-Item "$env:SystemRoot\System32\$dll" $helper
}
if (-not (Test-Path "$helper\voges_updater.exe")) { throw 'Missing Voges Updater' }
$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) { choco install innosetup --no-progress -y }
& $iscc "/DAppVersion=$Version" "/DNativeBundle=$stage" "$root\packaging\windows\voges_click.iss"
if ($LASTEXITCODE -ne 0) { throw 'Inno Setup failed' }
