param(
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$Installer
)
$ErrorActionPreference = 'Stop'
$uninstall = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\{00510662-5D67-44D0-A644-09B03720C65D}_is1'
if ($env:GITHUB_ACTIONS -ne 'true' -or (Test-Path $uninstall)) {
    throw 'Use a clean Windows CI runner'
}
$old = Join-Path $env:RUNNER_TEMP 'voges-click-1.2.1.exe'
Invoke-WebRequest -Uri 'https://github.com/omanoloneto/voges-click/releases/download/v1.2.1/VogesClick-windows-setup.exe' -OutFile $old
if ((Get-FileHash $old).Hash -ne 'faf225f8b324dcc2ed8c641cd4756da606319a12b3cb0a7e0ce2847f0e76d173') {
    throw 'Unexpected 1.2.1 installer'
}
function Install-ClickPackage([string]$File, [string]$Expected) {
    $process = Start-Process -Wait -PassThru -FilePath $File -ArgumentList '/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/CURRENTUSER'
    if ($process.ExitCode -ne 0 -or (Get-ItemProperty $uninstall).DisplayVersion -ne $Expected) {
        throw "Install failed for $Expected"
    }
}
Install-ClickPackage $old '1.2.1'
$location = (Get-ItemProperty $uninstall).InstallLocation
$preferences = Join-Path $env:APPDATA 'omanoloneto\Voges Click'
New-Item -Force -ItemType Directory -Path $preferences | Out-Null
Set-Content -Path "$preferences\shared_preferences.json" -Value '{"flutter.app_language":"pt"}' -Encoding utf8NoBOM
$extension = 'HKCU:\Software\Classes\.psd'
$default = (Get-Item $extension).GetValue('')
Install-ClickPackage $Installer $Version
if ($location -ne (Get-ItemProperty $uninstall).InstallLocation -or
    -not (Test-Path "$location\updater\voges_updater.exe") -or
    $default -ne (Get-Item $extension).GetValue('') -or
    'VogesClick.Image' -notin (Get-Item "$extension\OpenWithProgids").GetValueNames()) {
    throw 'The update changed the installation or the file associations'
}
$png = (Resolve-Path 'assets\icon\icon.png').Path
$app = Start-Process "$location\voges_click.exe" -ArgumentList "`"$png`"" -PassThru
try {
    for ($i = 0; $i -lt 45; $i++) {
        Start-Sleep -Seconds 1
        $app.Refresh()
        if ($app.HasExited) { throw 'Editor did not start' }
        if ($app.MainWindowTitle -like '*icon.png*') { break }
    }
    if ($app.MainWindowTitle -notlike '*icon.png*' -or
        (Get-ItemProperty 'HKCU:\Software\omanoloneto\Voges Click').app_language -ne 'pt') {
        throw 'Opening the picture or migrating language failed'
    }
} finally {
    if (-not $app.HasExited) { $null = $app.CloseMainWindow() }
}

# A cópia temporária deve iniciar mesmo se não puder limpar execuções antigas.
# A sessão sem LOCALAPPDATA exibe a falha de acesso sem consultar a rede.
$temporary = Join-Path ([IO.Path]::GetTempPath()) "voges-updater-$([guid]::NewGuid())"
New-Item -ItemType Directory -Path $temporary | Out-Null
Copy-Item -Recurse (Join-Path $location 'updater') "$temporary\app"
$editor = (Resolve-Path (Join-Path $location 'voges_click.exe')).Path
$arguments = @('--voges-updater', ('"--relaunch={0}"' -f $editor))
$updater = Start-Process "$temporary\app\voges_updater.exe" -WorkingDirectory $temporary `
    -ArgumentList $arguments -Environment @{ LOCALAPPDATA = $null } -PassThru
try {
    for ($i = 0; $i -lt 45; $i++) {
        Start-Sleep -Seconds 1
        $updater.Refresh()
        if ($updater.HasExited) { throw "Updater exited with code $($updater.ExitCode)" }
        if ($updater.MainWindowTitle -eq 'Voges Updater') { break }
    }
    if ($updater.MainWindowTitle -ne 'Voges Updater') { throw 'Updater window did not open' }
} finally {
    if (-not $updater.HasExited) { $updater.Kill() }
}
