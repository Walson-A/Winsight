# Winsight

📚 **Documentation complète : [docs/](docs/README.md)** (architecture,
décisions, pont UI↔C++, roadmap).

Plugin **VST3 (Windows)** analyseur-conseiller pour FL Studio : il lit le son
(audio live du DAW ou sample importé), détecte **tonalité** et **BPM**, et
recommande des réglages de **reverb synchronisés au tempo** (pre-delay + decay
sur des divisions rythmiques). Le signal audio ressort **strictement inchangé** —
Winsight n'est pas un effet.

## Prérequis

- Visual Studio Build Tools 2026 (workload C++) — CMake et Ninja sont bundlés
- Node.js ≥ 20 (UI Vite + TypeScript)
- SDK WebView2 : paquet NuGet `Microsoft.Web.WebView2` extrait dans
  `libs/webview2/` (non versionné) :

```powershell
$ver = "1.0.3485.44"
$dir = "libs\webview2\Microsoft.Web.WebView2.$ver"
New-Item -ItemType Directory -Force $dir | Out-Null
Invoke-WebRequest "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/$ver" -OutFile wv2.zip
Expand-Archive wv2.zip $dir; Remove-Item wv2.zip
```

## Build

```powershell
git clone --recurse-submodules <repo>
cd ui; npm install; cd ..
pwsh scripts/build-ui.ps1        # produit ui/dist/ui.zip (UI embarquée)

cmake -B build -G "Visual Studio 18 2026" -A x64 `
      -DJUCE_WEBVIEW2_PACKAGE_LOCATION="$PWD\libs\webview2"
cmake --build build --config Release
```

Sorties : `build\Winsight_artefacts\Release\VST3\Winsight.vst3` et
`build\Winsight_artefacts\Release\Standalone\Winsight.exe`.

## Dev de l'UI avec hot reload

```powershell
cd ui; npm run dev               # Vite sur http://localhost:5173
cmake -B build -DWINSIGHT_USE_DEV_SERVER=ON
cmake --build build --config Debug
```

Le Standalone (`build\Winsight_artefacts\Debug\Standalone\Winsight.exe`) charge
alors l'UI depuis le dev server : modifier `ui/src/**` se reflète sans rebuild C++.

## Notes FL Studio

- Placer Winsight en insert sur une piste mixer.
- Décocher **« Allow smart disable »** dans le wrapper FL, sinon FL suspend le
  plugin quand la piste est silencieuse et l'analyse live gèle.

## Licence

Projet destiné à être publié en open-source (AGPLv3 prévu) : JUCE est utilisé
sous AGPLv3, le SDK VST3 sous GPLv3, MiniBPM (à venir) sous GPLv2+.
