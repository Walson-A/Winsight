# Builde l'UI web et produit ui/dist/ui.zip, que CMake embarque en BinaryData.
# Usage : pwsh scripts/build-ui.ps1   (puis reconfigurer CMake si le zip vient d'apparaître)
$ErrorActionPreference = "Stop"

$root = Split-Path $PSScriptRoot -Parent

$cmake = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if (-not (Test-Path $cmake)) { $cmake = "cmake" }

Push-Location "$root\ui"
try {
    npm run build
    if ($LASTEXITCODE -ne 0) { throw "npm run build a échoué" }

    Push-Location dist
    try {
        if (Test-Path ui.zip) { Remove-Item ui.zip }
        $entries = Get-ChildItem -Name | Where-Object { $_ -ne "ui.zip" }
        & $cmake -E tar cf ui.zip --format=zip -- @($entries)
        if ($LASTEXITCODE -ne 0) { throw "création du zip échouée" }
    }
    finally { Pop-Location }

    Write-Host "OK : $root\ui\dist\ui.zip"
}
finally { Pop-Location }
