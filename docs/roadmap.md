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

## M2 — Sample importé ✅ (2026-07-11)

- C++ : `SampleAnalyzer` (décodage `AudioFormatManager`, MiniBPM + candidats
  ×2/÷2, peak/RMS/crest, centroïde spectral) partagé entre le plugin et le CLI ;
  `AnalysisEngine` (thread de fond, snapshot `shared_ptr` atomique) ; fonction
  native `importSample` (FileChooser) ; événement `analysis` vers l'UI.
- UI : carte sample (BPM détecté + candidats cliquables pour corriger l'octave,
  durée/format, traits interprétés : percussivité, brillance, niveau avec
  conseils reverb) ; choix de la source de tempo host/sample/manuel
  (`bpmSource.ts`).
- Harnais MIR : `tests/generate_corpus.py` (boucles batterie synthétiques à
  BPM connus, reproductibles) + `tests/run_mir_tests.py` via le CLI.

Vérifié : 15 tests vitest ; corpus 7 boucles → **4 OK, 3 OCTAVE, 0 FAIL**
(l'erreur d'octave est l'ambiguïté ×2/÷2 attendue — la bonne valeur est dans
les candidats, corrigeable en un clic dans l'UI) ; pluginval strictness 10.
Import par drag & drop : reporté à M4 (le drop de fichiers OS dans une WebView2
ne donne pas le chemin complet au JS — passera par un overlay JUCE natif).

## M3 — Tonalité (offline) ✅ (2026-07-11) + drag & drop

- `KeyEstimator` maison : chromagramme (FFT 8192, 55 Hz–1,76 kHz, fenêtre de
  Hann) + corrélation de Pearson avec 5 profils de tonalité aux constantes
  reprises des sources de référence (libKeyFinder « affiné », Krumhansl,
  Temperley, Sha'ath, EDMA). Sortie : key, notation Camelot, force + marge.
- Corpus tonalité : 8 boucles harmoniques synthétiques (I-IV-V-I / i-iv-v-i)
  → **8/8 pour les 5 profils**, marges 0,25-0,33. Corpus volontairement facile :
  le départage des profils se fera sur des samples réels (comparaison
  is_KeyFinder/Mixxx à faire).
- UI : tonalité + Camelot + confiance (force × marge) dans la carte sample.
- **Drag & drop** : sur toute la fenêtre, géré en HTML5 par la page avec
  overlay « Relâche pour analyser » ; les octets transitent par le bridge et
  sont reconstruits en fichier temporaire (voir décision D11 — deux approches
  natives abandonnées avant celle-ci).

## M3-live — Tonalité en temps réel ✅ (2026-07-11)

- `LiveTap` : ring buffer mono lock-free (AbstractFifo) alimenté par
  processBlock — zéro allocation/verrou côté audio, best-effort côté lecture.
- `LiveChromagram` : fenêtre glissante avec décroissance exponentielle (~12 s
  de constante de temps) ; les fenêtres quasi silencieuses (< −60 dB RMS) sont
  ignorées → la dernière estimation persiste à l'arrêt du transport.
- `AnalysisEngine` consomme le tap toutes les ~100 ms et publie la tonalité
  live ~2×/s ; l'éditeur la pousse dans l'événement `transport` ; carte
  « Tonalité du flux (live) » avec Camelot, confiance et matière accumulée.

Vérifié : build sans warnings, Standalone OK (le chemin live tourne sur
l'entrée audio), pluginval strictness 10 SUCCESS. Validation musicale en
conditions réelles (FL, morceau en lecture) : à faire par l'utilisateur.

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
