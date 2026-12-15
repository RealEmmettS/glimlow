# Exercise the real machine-wide package only on a disposable GitHub Windows VM.
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:RUNNER_OS -ne 'Windows') {
    throw 'Run this test in the hosted Windows workflow.'
}
Set-Location (Split-Path $PSScriptRoot -Parent)
$release = (Resolve-Path 'dist\ScreenFractal-x64.msi').Path
$app = Join-Path $env:ProgramFiles 'Screen Fractal\ScreenFractal.exe'
$saver = Join-Path $env:SystemRoot 'System32\ScreenFractal.scr'
$link = Join-Path ([Environment]::GetFolderPath('CommonPrograms')) 'Screen Fractal.lnk'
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
        if ((Get-FileHash $path).Hash -ne (Get-FileHash 'dist\ScreenFractal.exe').Hash) { throw "Unexpected payload $path" }
    }
    if (!(Test-Path $link)) {throw 'Missing Start menu shortcut'}
    $items = @(Get-ItemProperty 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\*' |
        Where-Object { $_.DisplayName -eq 'Screen Fractal' })
    if ($items.Count -ne 1 -or $items[0].DisplayVersion -ne '1.0.1') {throw 'Unexpected installed version'}
}
function Assert-Clean {
    foreach ($path in @($app,$saver,$link)) {if (Test-Path -LiteralPath $path) {throw "Unexpected file $path"}}
}
Assert-Clean
& '.\installer\package.ps1' -Version '1.0.0' -Output 'build\prior'
$older = (Resolve-Path 'build\prior\ScreenFractal-x64.msi').Path
Invoke-MsiCheck '/i' $older 'InstallOlderFixture'
Invoke-MsiCheck '/i' $release 'Upgrade'
Assert-Payload
Invoke-MsiCheck '/x' $release 'RemoveUpgrade'
Assert-Clean
Invoke-MsiCheck '/i' $release 'CleanInstall'
Assert-Payload
Remove-Item -LiteralPath $saver
Invoke-MsiCheck '/fa' $release 'RepairMissingSaver'
Assert-Payload
Invoke-MsiCheck '/x' $release 'Uninstall'
Assert-Clean
