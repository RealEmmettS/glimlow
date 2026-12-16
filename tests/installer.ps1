# Exercise the real machine-wide package only on a disposable GitHub Windows VM.
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_OS -ne 'Windows') {
    throw 'Run this test in the hosted Windows workflow.'
}
Set-Location (Split-Path $PSScriptRoot -Parent)
$version = (Get-Content VERSION -Raw).Trim()
$release = (Resolve-Path 'dist\Glimlow-x64.msi').Path
$app = Join-Path $env:ProgramFiles 'Glimlow\Glimlow.exe'
$saver = Join-Path $env:SystemRoot 'System32\ScreenFractal.scr'
$link = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'Glimlow.lnk'
$oldApp = Join-Path $env:ProgramFiles 'Screen Fractal\ScreenFractal.exe'
$oldLink = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'Screen Fractal.lnk'
function Invoke-MsiCheck($Action,$Package,$Stage) {
    $log = Join-Path $PWD "build\$Stage.log"
    $process = Start-Process -FilePath msiexec.exe -Wait -PassThru -WindowStyle Hidden -ArgumentList "$Action `"$Package`" /quiet /norestart /L*v `"$log`""
    if ($process.ExitCode -ne 0) {
        Select-String -Path $log -Pattern 'Return value 3|Error [0-9]+|requires 64-bit' -Context 6,1
        throw "$Stage failed with exit code $($process.ExitCode)"
    }
    Write-Host "$Stage passed"
}
function Assert-Payload {
    foreach ($path in @($app,$saver)) {
        $info = (Get-Item -LiteralPath $path).VersionInfo
        if ($info.ProductName -ne 'Glimlow' -or $info.FileDescription -ne 'Glimlow' -or $info.FileVersion -ne "$version.0") {
            throw "Wrong product metadata at $path"
        }
        if ((Get-FileHash $path).Hash -ne (Get-FileHash 'dist\Glimlow.exe').Hash) { throw "Unexpected payload $path" }
    }
    if ((Test-Path $oldApp) -or (Test-Path $oldLink)) {throw 'Obsolete app or shortcut left behind'}
    if (!(Test-Path $link)) {throw 'Missing Start menu shortcut'}
    $items = @(Get-ItemProperty 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*' |
        Where-Object { $_.DisplayName -in @('Glimlow','Screen Fractal') })
    if ($items.Count -ne 1 -or $items[0].DisplayName -ne 'Glimlow' -or $items[0].DisplayVersion -ne $version) {throw 'Unexpected installed version'}
}
function Assert-Clean {
    foreach ($path in @($app,$saver,$link,$oldApp,$oldLink)) {if (Test-Path -LiteralPath $path) {throw "Unexpected file $path"}}
}
Assert-Clean
$older = Join-Path $PWD 'build\ScreenFractal-1.0.1.msi'
Invoke-WebRequest -Uri 'https://github.com/RealEmmettS/glimlow/releases/download/v1.0.1/ScreenFractal-x64.msi' -OutFile $older
if ((Get-FileHash -LiteralPath $older -Algorithm SHA256).Hash -ne '3449b9f32631dfe5a948e982e183b509e5dc37d95e6accd1a9a1a745bbb7bf54') {
    throw 'Unexpected Screen Fractal installer checksum'
}
Invoke-MsiCheck '/i' $older 'InstallScreenFractal'
foreach ($path in @($oldApp,$oldLink,$saver)) {
    if (!(Test-Path -LiteralPath $path)) {throw "Missing legacy file $path"}
}
Invoke-MsiCheck '/i' $release 'Upgrade'
Assert-Payload
Invoke-MsiCheck '/x' $release 'RemoveUpgrade'
Assert-Clean
$prior = Join-Path $PWD 'build\Glimlow-1.1.0.msi'
Invoke-WebRequest -Uri 'https://github.com/RealEmmettS/glimlow/releases/download/v1.1.0/Glimlow-x64.msi' -OutFile $prior
if ((Get-FileHash -LiteralPath $prior -Algorithm SHA256).Hash -ne '6cc5a38938ef4403eec88f88166dd979aa0c1361a257e1928050e60bda604d3f') {
    throw 'Unexpected Glimlow 1.1.0 installer checksum'
}
Invoke-MsiCheck '/i' $prior 'InstallGlimlow1'
Invoke-MsiCheck '/i' $release 'UpgradeGlimlow1'
Assert-Payload
Invoke-MsiCheck '/x' $release 'RemoveGlimlowUpgrade'
Assert-Clean
Invoke-MsiCheck '/i' $release 'CleanInstall'
Assert-Payload
Remove-Item -LiteralPath $saver
Invoke-MsiCheck '/fa' $release 'RepairMissingSaver'
Assert-Payload
Invoke-MsiCheck '/x' $release 'Uninstall'
Assert-Clean
