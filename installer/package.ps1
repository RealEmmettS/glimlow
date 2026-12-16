param([string]$WixBin = $env:WIX_BIN, [version]$Version = (Get-Content "$PSScriptRoot/../VERSION" -Raw).Trim(),[string]$Output = 'dist')
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
if (!$WixBin) {
    $WixBin = Join-Path $PWD '.tools\wix3141'
    if (!(Test-Path "$WixBin\light.exe")) {
        $archive = Join-Path $PWD '.tools\wix314-binaries.zip'
        New-Item -ItemType Directory -Force -Path $WixBin | Out-Null
        $url = 'https://github.com/wixtoolset/wix3/releases/download/wix3141rtm/wix314-binaries.zip'
        Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile $archive
        if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne '6AC824E1642D6F7277D0ED7EA09411A508F6116BA6FAE0AA5F2C7DAA2FF43D31') {
            throw 'Unexpected WiX archive checksum'
        }
        Expand-Archive -LiteralPath $archive -DestinationPath $WixBin -Force
    }
}
New-Item -ItemType Directory -Force -Path $Output | Out-Null
$license = ((Get-Content -Raw LICENSE).Trim() -replace '\r?\n','\par ')
Set-Content -Path build\license.rtf -Encoding ascii -Value ('{\rtf1\ansi\deff0{\fonttbl{\f0 Segoe UI;}}\f0\fs19 '+$license+'}')
& "$WixBin\candle.exe" -nologo "-dVersion=$Version" -out build\product.wixobj installer\product.wxs
if ($LASTEXITCODE) {throw 'WiX compilation failed'}
$msi = Join-Path $Output 'Glimlow-x64.msi'
& "$WixBin\light.exe" -nologo -ext "$WixBin\WixUIExtension.dll" -pdbout build\product.wixpdb -out $msi build\product.wixobj
if ($LASTEXITCODE) {throw 'WiX linking failed'}
Copy-Item build\Release\Glimlow.exe,build\Release\Glimlow.scr -Destination $Output
# Preserve existing /releases/latest/download links through the rename.
$files = foreach ($suffix in @('-x64.msi','.exe','.scr')) {
    Copy-Item -LiteralPath (Join-Path $Output "Glimlow$suffix") -Destination (Join-Path $Output "ScreenFractal$suffix")
    "Glimlow$suffix"
    "ScreenFractal$suffix"
}
$sums = foreach ($file in $files) {
    $hash = Get-FileHash -LiteralPath (Join-Path $Output $file) -Algorithm SHA256
    "$($hash.Hash.ToLowerInvariant())  $file"
}
$sums | Set-Content -Path (Join-Path $Output 'SHA256SUMS.txt') -Encoding ascii
