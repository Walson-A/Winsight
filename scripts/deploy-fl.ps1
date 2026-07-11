# Copie le Winsight.vst3 fraîchement buildé dans C:\Program Files\Common Files\VST3
# (le seul dossier VST3 que scanne le Plugin Manager de FL sur cette machine).
# S'auto-élève : une invite UAC apparaît, l'accepter.
$source = Join-Path (Split-Path $PSScriptRoot -Parent) "build\Winsight_artefacts\Release\VST3\Winsight.vst3"
$dest = "C:\Program Files\Common Files\VST3"

if (-not (Test-Path "$source\Contents")) {
    Write-Error "Bundle introuvable ($source) — builder d'abord."
    exit 1
}

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if ($principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Copy-Item -Recurse -Force $source $dest
    Write-Host "OK : $dest\Winsight.vst3"
}
else {
    Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile', '-Command', "Copy-Item -Recurse -Force '$source' '$dest'"
    if (Test-Path "$dest\Winsight.vst3\Contents") { Write-Host "OK : $dest\Winsight.vst3" }
    else { Write-Error "La copie n'a pas abouti (UAC refusée ?)" }
}
