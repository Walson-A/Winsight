# Roadmap & état d'avancement

Jalons courts, chacun livrable et vérifié. La valeur utilisateur arrive avant
la difficulté technique : M1 rend le plugin utilisable en prod sans une ligne
de DSP dur ; la détection de tonalité (le vrai morceau) arrive en M3.

## M0 — Chaîne de build ✅ (2026-07-11)

Squelette CMake + JUCE 8.0.14, VST3 + Standalone, passthrough strict, WebView2
avec UI Vite embarquée (zip → BinaryData) et pont natif minimal
(`getPluginInfo`).

Vérifié : build Release OK ; Standalone lancé, WebView2 initialisée (user data
folder + processus msedgewebview2) ; entrées du zip validées ; **pluginval
v1.0.4 strictness 10 : SUCCESS** (tests GUI exclus, l'éditeur étant validé via
le Standalone).

## M1 — Utilisable : playhead + calcul reverb + presets ✅ (2026-07-11)

- C++ : lecture playhead par bloc (BPM, signature, lecture) → atomics
  (`HostTransport`) → timer 15 Hz → événement `transport` vers l'UI (gaté
  `uiReady`). Heartbeat « flux audio inactif » (détecte le smart disable de FL).
- TS : `reverbCalc.ts` (divisions musicales, pre-delay/decay calés sur les
  mesures) + `presets.ts` (matrice 6 sources × 4 ambiances avec notes
  pédagogiques) + UI : BPM host (ou saisie manuelle hors host), sélecteurs,
  valeurs en ms + divisions, table des divisions au BPM courant.

Vérifié : 9 tests vitest (dont l'exemple de référence 140 BPM), build sans
warnings, réactivité contrôlée dans le navigateur, pluginval strictness 10
SUCCESS. Reste à confirmer par l'utilisateur : BPM live dans FL Studio.

## M2 — Sample importé

Import fichier (fonction native + drag & drop), décodage `AudioFormatManager`,
MiniBPM + stats offline, CLI `tools/analyze_cli` (wav → key/BPM/stats texte)
+ corpus de samples de référence dans `tests/` pour la non-régression.

## M3 — Tonalité (le morceau pédagogique)

`Chromagram` + `KeyEstimator` maison (profils Krumhansl / Temperley / Sha'ath /
EDMA comparés sur le corpus). D'abord offline sur sample, puis live sur le FIFO
avec confiance progressive. Bascule libKeyFinder si < ~70 % de réussite corpus.

## M4 — Polish

Sauvegarde d'état (`getStateInformation`), garde-fous WebView complets,
pluginval en CI locale, doc utilisateur FL (smart disable), éventuel installeur.

## Méthode de vérification (chaque jalon)

1. Build Release + Standalone lancé.
2. `cd ui && npm test` (vitest) pour la logique TS.
3. `pluginval --strictness-level 10 --skip-gui-tests` sur le VST3.
4. MIR (M2+) : `analyze_cli` sur le corpus de référence, taux de réussite chiffré.
5. FL Studio en dernier : insert mixer, null-test du passthrough, smart disable
   décoché.
