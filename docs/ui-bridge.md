# Le pont UI ↔ C++

## Vue d'ensemble

L'UI est une page web (Vite + TypeScript) affichée dans une
`juce::WebBrowserComponent` (backend WebView2). Trois canaux la relient au C++ :

| Canal | Sens | Usage chez nous |
|---|---|---|
| **Fonctions natives** | JS → C++ (retour par Promise) | `getPluginInfo()`, `uiReady()`, `importSample()`, `analyzeSampleData(nom, base64)` (fichiers droppés : la WebView n'expose pas leur chemin, la page envoie les octets — décision D11) |
| **Événements** | C++ → JS (broadcast JSON) | `transport` (~15 Hz) : BPM, signature, lecture, flux audio, tonalité live + chroma ; `analysis` : résultat d'analyse de sample |
| **ResourceProvider** | C++ sert les fichiers de la page | l'UI elle-même (`ui.zip` embarqué) |

Le tout vient du package npm officiel `juce-framework-frontend` — qui n'est
**pas sur le registre npm** : il s'installe par chemin de fichier depuis le
submodule (`"juce-framework-frontend": "file:../libs/JUCE/modules/juce_gui_extra/native/javascript"`).
C'est pour ça que l'emplacement du submodule JUCE ne doit pas bouger.

## Côté C++ (`src/PluginEditor.cpp`)

Tout se déclare dans `WebBrowserComponent::Options` :

- `.withBackend (Backend::webview2)` — **obligatoire** : sans ça, JUCE retombe
  silencieusement sur le vieux moteur IE et rien ne marche.
- `.withWinWebView2Options (... .withUserDataFolder (...))` — **obligatoire**
  dans un plugin : WebView2 doit pouvoir écrire son cache quelque part
  (`%APPDATA%\Winsight\WebView2`), sinon l'initialisation échoue dans le host.
- `.withNativeIntegrationEnabled()` — active `window.__JUCE__` côté JS.
- `.withResourceProvider (lookUpResource, allowedOrigin)` — sert `index.html`,
  JS, CSS depuis le zip embarqué. En mode dev server, `allowedOrigin` doit être
  l'origin de Vite (`http://localhost:5173`) sinon les fetch vers le backend
  sont bloqués.
- `.withNativeFunction ("nom", lambda)` — expose une fonction au JS ; la
  lambda reçoit les arguments et un callback de complétion (invocable depuis
  n'importe quel thread).

Émission d'événements : `webView.emitEventIfBrowserIsVisible ("transport", var)`.

## Côté TS (`ui/src/bridge.ts`)

```ts
import { getNativeFunction } from "juce-framework-frontend";

// JS → C++ : retourne une Promise
const info = await getNativeFunction("getPluginInfo")();

// C++ → JS : s'abonner à un événement
window.__JUCE__.backend.addEventListener("transport", (payload) => { ... });
```

`bridge.ts` est la **seule** porte d'entrée vers `window.__JUCE__` : le reste
de l'UI consomme des fonctions typées. En dev navigateur (hors plugin), le
package JUCE polyfille `window.__JUCE__` : le pont est inactif mais la page
tourne, et `isRunningInPlugin()` permet de l'afficher.

## La règle d'or : `uiReady`

**Le C++ n'émet jamais d'événement avant que le JS ait appelé `uiReady`.**
Émettre vers une page pas encore chargée fige le DAW (bug JUCE/WebView2
reproduit dans FL Studio). Séquence :

```
éditeur ouvert → WebView charge index.html → main.ts appelle uiReady()
→ le C++ arme son timer d'émission → events "transport" à ~15 Hz
```

L'éditeur peut être fermé/rouvert à volonté : chaque nouvelle page relance ce
cycle, et l'UI se réhydrate entièrement depuis les données du processor (l'UI
n'est jamais une source de vérité).

## Cycle de vie & dev

- Fenêtre fermée = WebView détruite = tout le state JS perdu. Normal et prévu.
- En dev (`-DWINSIGHT_USE_DEV_SERVER=ON`), la WebView charge
  `http://localhost:5173` : hot reload Vite, pas de rebuild C++.
- En release, la page vient de `ui/dist/ui.zip` (BinaryData), produit par
  `scripts/build-ui.ps1`. Vite est configuré avec `base: "./"` pour que les
  chemins d'assets restent relatifs (la racine du ResourceProvider n'est pas `/`).
