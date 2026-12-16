param([string]$Target = 'ALL_BUILD', [switch]$Package, [string]$WixBin = $env:WIX_BIN)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {throw "$Program returned $LASTEXITCODE"}
}
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {throw 'Install Visual Studio C++ desktop tools with the Windows SDK and CMake'}
$cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (!(Test-Path $cmake)) { $cmake = (Get-Command cmake).Source }
Invoke-Checked $cmake @('-S','.','-B','build','-A','x64')
Invoke-Checked $cmake @('--build','build','--config','Release','--target',$Target,'--parallel')
if ($Package) {
    Invoke-Checked '.\build\Release\FractalLab.exe' @('verify')
    Invoke-Checked "$([IO.Path]::GetDirectoryName($cmake))\ctest.exe" @("--test-dir","build","-C","Release","--output-on-failure")
    & "$PSScriptRoot\installer\package.ps1" -WixBin $WixBin
}
