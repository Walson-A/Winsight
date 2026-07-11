# Build & workflow de dev

## Prérequis

| Outil | Détail |
|---|---|
| Visual Studio **Build Tools 2026** (v18) | workload C++ ; CMake 4.1 et Ninja sont bundlés (pas besoin de les installer). Pas de VS2022 sur cette machine — inutile de l'installer. |
| Node.js ≥ 20 | UI Vite + TypeScript |
| SDK WebView2 | paquet NuGet extrait dans `libs/webview2/` (gitignoré), voir ci-dessous |
| JUCE 8.0.14 | submodule `libs/JUCE` (`git clone --recurse-submodules`) |

Le CMake bundlé n'est pas dans le PATH :
`C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`

### SDK WebView2 (une fois par machine)

```powershell
$ver = "1.0.3485.44"      # version recommandée par JUCE 8.0.14
$dir = "libs\webview2\Microsoft.Web.WebView2.$ver"
New-Item -ItemType Directory -Force $dir | Out-Null
Invoke-WebRequest "https://www.nuget.org/api/v2/package/Microsoft.Web.WebView2/$ver" -OutFile wv2.zip
Expand-Archive wv2.zip $dir; Remove-Item wv2.zip
```

CMake le trouve via `-DJUCE_WEBVIEW2_PACKAGE_LOCATION` (voir ci-dessous). La lib
`WebView2LoaderStatic.lib` est liée statiquement (`JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1`) :
rien à distribuer à côté du .vst3.

## Build release complet

```powershell
cd ui; npm install; cd ..
pwsh scripts/build-ui.ps1        # tsc + vite build + ui/dist/ui.zip

cmake -B build -G "Visual Studio 18 2026" -A x64 `
      -DJUCE_WEBVIEW2_PACKAGE_LOCATION="$PWD\libs\webview2"
cmake --build build --config Release --parallel
```

Sorties :
- `build\Winsight_artefacts\Release\VST3\Winsight.vst3`, **copié automatiquement**
  après build dans `%LOCALAPPDATA%\Programs\Common\VST3` (emplacement VST3
  par utilisateur du standard Steinberg — pas de droits admin, scanné par FL).
- `build\Winsight_artefacts\Release\Standalone\Winsight.exe` → harnais de dev
  quotidien, aucune DAW nécessaire.

⚠️ Un `.vst3` moderne est un **dossier-bundle** (`Winsight.vst3\Contents\…`) :
toujours copier le dossier entier. Éviter les dossiers custom type
`C:\FL Studio\VST` pour les VST3 : ils sont pensés pour les VST2 (.dll).

**Sur cette machine, le Plugin Manager de FL ne scanne que
`C:\Program Files\Common Files\VST3`** (vérifié dans ses « Plugin search
paths ») — il ignore le dossier par utilisateur. Après un build, déployer pour
FL avec :

```powershell
pwsh scripts/deploy-fl.ps1     # copie élevée (invite UAC à accepter)
```

Dans FL Studio après un premier déploiement : Options → **Manage plugins** →
**Find installed plugins** (relancer le scan), puis dans la liste des résultats
cocher l'**étoile** de Winsight pour qu'il apparaisse dans le menu des effets
du mixer (catégorie Effects, pas Generators).

⚠️ Si `ui/dist/ui.zip` vient d'être créé pour la première fois, **relancer la
configuration CMake** (le zip est détecté à la configuration, pas au build).

## Dev UI avec hot reload (le workflow confortable)

```powershell
cd ui; npm run dev               # Vite sur http://localhost:5173, laisser tourner

cmake -B build -G "Visual Studio 18 2026" -A x64 `
      -DJUCE_WEBVIEW2_PACKAGE_LOCATION="$PWD\libs\webview2" `
      -DWINSIGHT_USE_DEV_SERVER=ON
cmake --build build --config Debug
build\Winsight_artefacts\Debug\Standalone\Winsight.exe
```

La WebView charge alors `http://localhost:5173` : chaque modification de
`ui/src/**` se recharge à chaud, **sans recompiler le C++**. On ne recompile le
C++ que quand on touche à `src/`.

En dev navigateur pur (`npm run dev` + Chrome), l'UI tourne aussi : le package
JUCE polyfille `window.__JUCE__`, le pont natif est simplement inactif et l'UI
l'affiche.

## Tests

```powershell
cd ui; npm test                  # vitest : calcul reverb, presets, source BPM, traits
```

Non-régression MIR (BPM détecté sur corpus synthétique à vérités connues) :

```powershell
python tests/generate_corpus.py   # une fois (corpus gitignoré, reproductible)
python tests/run_mir_tests.py     # verdicts OK / OCTAVE / FAIL par boucle
```

`OCTAVE` = la vérité terrain est dans les candidats mais pas en tête (ambiguïté
double/moitié classique) : toléré et signalé, l'UI permet de corriger en un clic.

pluginval (validation VST3, embarque le validator Steinberg à strictness ≥ 5) :

```powershell
pluginval.exe --strictness-level 10 --skip-gui-tests --validate build\Winsight_artefacts\Release\VST3\Winsight.vst3
```

Binaire : https://github.com/Tracktion/pluginval/releases (v1.0.4).

## Dépannage

- **WebView blanche / erreur au chargement** : vérifier que le runtime WebView2
  Evergreen est installé (préinstallé Win11 et Win10 à jour) ; vérifier
  `%APPDATA%\Winsight\WebView2` accessible en écriture.
- **`ui.zip` absent au configure** : la page de secours s'affiche dans le
  plugin avec les instructions ; lancer `scripts/build-ui.ps1` puis reconfigurer.
- **FL Studio : l'analyse/l'affichage gèle quand la piste est silencieuse** :
  décocher « Allow smart disable » dans le wrapper FL (FL suspend sinon
  complètement le plugin). L'UI affiche « flux audio inactif » dans ce cas.
- **Valeurs de tempo bizarres dans FL** : symptôme classique de l'API dépréciée
  `getCurrentPosition()` — on utilise `getPosition()`, ne pas régresser.
