# Architecture

## Vue d'ensemble : 3 threads, flux à sens unique

```
  Audio DAW (FL)          Sample importé (wav/mp3/flac)
       │                            │
       ▼                            │
  THREAD AUDIO  ──────────► Sortie audio inchangée
  processBlock : copie le signal tel quel,
  pousse dans FIFO lock-free, lit le playhead
  (BPM, signature, transport). Zéro alloc/lock/FFT.
       │ FIFO lock-free              │ décodage + analyse offline
       ▼                            ▼
  THREAD D'ANALYSE (arrière-plan, juce::Thread)
  Chromagramme→tonalité · MiniBPM (sample) · stats
       │ publie un AnalysisSnapshot immuable
       ▼ (std::shared_ptr échangé atomiquement)
  THREAD MESSAGE : timer ~15 Hz → JSON → WebView
       ▼
  WEBVIEW (Vite+TS) : dashboard, presets,
  calcul reverb↔tempo, actions (import, choix)
       └──── fonctions natives (import sample, choix source) ────►
```

Pourquoi trois threads ? Parce que chacun a des contraintes incompatibles :

- **Thread audio** (appelé par le DAW) : temps réel dur. Un retard = un
  craquement audible chez l'utilisateur. Interdits absolus : allocation
  mémoire, verrou (mutex), I/O, FFT, appel système bloquant.
- **Thread d'analyse** : les FFT et la détection tonalité/BPM prennent des
  millisecondes à des secondes — inacceptable dans le thread audio, très bien
  dans un thread de fond qui consomme un FIFO.
- **Thread message** (l'UI de JUCE) : c'est le seul thread autorisé à toucher
  la WebView. Il lit des instantanés et les pousse en JSON.

## Modules C++ (`src/`)

### `PluginProcessor` — le passthrough
- Ne modifie **jamais** les canaux d'entrée (vérifiable par null-test : piste
  dupliquée en opposition de phase + Winsight = silence).
- Lit le playhead à **chaque bloc** via `AudioPlayHead::getPosition()` — jamais
  l'API dépréciée `getCurrentPosition()` (valeurs fausses connues dans FL).
  Le BPM du host est exact et suit les automations de tempo.
- Écrit l'état transport dans des `std::atomic` (pattern un-écrivain/n-lecteurs,
  pas de verrou).
- Tailles de blocs **variables** : FL Studio envoie nativement des chunks de
  taille quelconque. Aucune hypothèse de taille fixe nulle part.
- Latence déclarée : 0. Tail : 0.

### `AnalysisEngine` (M2/M3, thread de fond)
- Consomme le FIFO (mode live) ou un `AudioBuffer` complet (sample importé).
- Sous-modules prévus : `Chromagram` → `KeyEstimator` (corrélation de profils
  de tonalité), `TempoEstimator` (MiniBPM, offline), `StatsCollector`
  (percussivité, brillance, niveau).
- Publie un `AnalysisSnapshot` **immuable** échangé par `std::shared_ptr`
  atomique : les lecteurs ne voient jamais un état à moitié écrit.

### `PluginEditor` — la coquille WebView
- `WebBrowserComponent` avec backend **WebView2 explicite** (sans ça, JUCE
  retombe silencieusement sur le vieux moteur IE) + **user data folder**
  obligatoire (sinon échec d'initialisation dans les hosts).
- Sert l'UI via `ResourceProvider` : en release depuis `ui/dist/ui.zip`
  embarqué en BinaryData ; en dev depuis le serveur Vite (hot reload).
- **Tout l'état vit dans le processor.** L'éditeur (et la WebView, et tout le
  state JS) est détruit à la fermeture de la fenêtre et recréé à l'ouverture :
  l'UI doit se réhydrater entièrement à chaque chargement.

## Règles à ne jamais casser

1. `processBlock` n'écrit pas dans le buffer d'entrée, n'alloue pas, ne locke pas.
2. Aucune analyse (FFT, détection) dans le thread audio — tout passe par le FIFO.
3. Aucun `emitEvent`/`evaluateJavascript` avant que la page soit chargée
   (bug de freeze reproduit dans FL Studio — l'UI signale `uiReady` au C++).
4. La WebView n'est jamais une source de vérité : elle affiche des snapshots
   et envoie des commandes.
5. Le calcul reverb↔tempo vit côté TypeScript : c'est de la logique
   d'affichage pure, sans accès audio (testée par vitest).

## Live vs sample importé — le compromis

| | Live (audio DAW) | Sample importé |
|---|---|---|
| BPM | **Lu dans le host** : exact, gratuit, suit les automations | Détecté (MiniBPM), ~±1 %, candidats ×2/÷2 exposés |
| Tonalité | Chromagramme glissant, stable après ~5-15 s de matière harmonique | Plus fiable (tout le fichier d'un coup) |
| Stats | Fenêtre glissante | Valeurs globales exactes |
| Limites | Drums purs → pas de tonalité ; l'UI assume une confiance basse | Aucune notable |

Le beat-tracking temps réel (détecter le BPM d'un audio qui ne suit pas le
projet) est le problème le plus dur du domaine : hors scope v1, assumé.
