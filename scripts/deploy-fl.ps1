# Copie le Winsight.vst3 fraîchement buildé dans C:\Program Files\Common Files\VST3
# (le seul dossier VST3 que scanne le Plugin Manager de FL sur cette machine).
# S'auto-élève : une invite UAC apparaît, l'accepter.
$source = Join-Path (Split-Path $PSScriptRoot -Parent) "build\Winsight_artefacts\Release\VST3\Winsight.vst3"
$dest = "C:\Program Files\Common Files\VST3"

if (-not (Test-Path "$source\Contents")) {
    Write-Error "Bundle introuvable ($source) — builder d'abord."
    exit 1
}

# La réussite se vérifie sur l'horodatage du binaire (une simple existence
# validerait à tort une ancienne version restée en place).
$sourceBinary = "$source\Contents\x86_64-win\Winsight.vst3"
$destBinary = "$dest\Winsight.vst3\Contents\x86_64-win\Winsight.vst3"

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if ($principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Copy-Item -Recurse -Force $source $dest
}
else {
    try {
        Start-Process powershell -Verb RunAs -Wait -ErrorAction Stop -ArgumentList '-NoProfile', '-Command', "Copy-Item -Recurse -Force '$source' '$dest'"
    }
    catch {
        Write-Error "Élévation refusée ou annulée — rien n'a été copié."
        exit 1
    }
}

if ((Test-Path $destBinary) -and (Get-Item $destBinary).LastWriteTime -ge (Get-Item $sourceBinary).LastWriteTime) {
    Write-Host "OK : $dest\Winsight.vst3 (version du $((Get-Item $destBinary).LastWriteTime))"
}
else {
    Write-Error "Le binaire déployé est plus ancien que le build — copie non effectuée."
    exit 1
}
