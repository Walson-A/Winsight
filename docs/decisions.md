# Journal des décisions techniques

Format ADR allégé : chaque entrée dit **quoi**, **pourquoi**, et **ce qui la
remettrait en cause**. Décisions prises le 2026-07-11 (plan d'architecture
approuvé), vérifiées contre les sources primaires à cette date.

## D1 — JUCE 8 (8.0.14, submodule) plutôt qu'iPlug2/DPF/nih-plug
Meilleure documentation, plus grosse communauté, WebView UI de première classe
depuis JUCE 8, VST3 + Standalone out of the box. Pour un premier plugin, le
choix rationnel. *Remise en cause : improbable.*

## D2 — UI en WebView (Vite + TypeScript vanilla) plutôt qu'en natif JUCE
L'utilisateur vient du web : levier de productivité énorme. Un analyseur est un
dashboard, pas un mur de knobs temps réel — le pont JSON à ~15 Hz suffit
largement. Coûts assumés : ~50-100 Mo de RAM par éditeur ouvert (processus
msedgewebview2), runtime WebView2 requis (préinstallé Win10/11).
*Remise en cause : besoin d'un rendu 60 fps lourd (spectrogramme) — on
passerait ce composant précis en natif ou en canvas/WebGL.*

## D3 — En mode live, le BPM est lu dans le host, pas détecté
`AudioPlayHead::getPosition()` donne le tempo exact de FL à chaque bloc,
automations comprises, gratuitement. Le beat-tracking temps réel est le
problème le plus dur du domaine et n'apporte rien ici. La détection ne sert que
pour les samples importés. *Remise en cause : vouloir analyser un audio qui ne
suit pas le tempo du projet (v2 éventuelle).*

## D4 — MiniBPM pour le BPM des samples (aubio écarté)
aubio est abandonné (dernière release 2019, build waf pénible sous MSVC).
MiniBPM (Breakfast Quay) : 2 fichiers, zéro dépendance, GPLv2+, conçu
exactement pour estimer un tempo fixe sur un buffer, expose les candidats
×2/÷2. Plan B : SoundTouch `BPMDetect` (LGPL, vcpkg).
*Remise en cause : précision décevante sur le corpus de référence.*

## D5 — Détection de tonalité implémentée maison, libKeyFinder en plan B
L'algo (chromagramme + corrélation de 24 profils de tonalité) tient en ~300
lignes au-dessus de `juce::dsp::FFT`. C'est le morceau pédagogique du projet et
ça évite la dépendance FFTW. Profils à comparer : Krumhansl-Schmuckler,
Temperley, Sha'ath (celui de libKeyFinder), EDMA (tuné EDM).
*Critère de bascule chiffré : < ~70 % de bonnes détections sur le corpus de
référence là où libKeyFinder (port vcpkg, maintenu par l'équipe Mixxx) fait
nettement mieux.*

## D6 — Calcul reverb↔tempo côté TypeScript, pas C++
Logique d'affichage pure (aucun accès audio), testable en vitest, itération
rapide. Le C++ fournit les faits (BPM, signature, tonalité, stats), l'UI en
déduit les recommandations. *Remise en cause : besoin de réutiliser le calcul
hors UI (CLI…) — on le porterait alors en C++.*

## D7 — Licence : open-source (AGPLv3 prévu)
Décision utilisateur. Conséquences : JUCE utilisé sous AGPLv3 (splash screen
désactivé légitimement), SDK VST3 sous GPLv3, libs GPL autorisées (MiniBPM
GPLv2+). *Remise en cause : vente closed-source un jour → licences
commerciales JUCE/Steinberg + remplacement des libs GPL.*

## D8 — Toolchain : Build Tools 2026 + CMake (générateur « Visual Studio 18 2026 »)
La machine n'a pas VS2022 mais les Build Tools 2026 (MSVC 14.50), avec CMake
4.1 et Ninja bundlés. Tout fonctionne ; aucune raison d'installer autre chose.

## D9 — Le zip d'UI est embarqué en BinaryData, détecté à la configuration
Pattern officiel JUCE (WebViewPluginDemo) : `ui/dist/ui.zip` → BinaryData →
`ResourceProvider`. Si le zip est absent, une page de secours explique quoi
faire — le build C++ ne casse jamais à cause de l'UI. Le nom `ui.zip` est
court à dessein : il détermine le symbole `BinaryData::ui_zip`.

## D10 — Événements C++→JS gatés par un signal `uiReady` venant du JS
Bug documenté (forum JUCE) : appeler `evaluateJavascript`/`emitEvent` avant le
premier chargement de page fige le DAW — reproduit dans FL Studio. Le flux
d'init est donc : la page charge → le JS appelle la fonction native `uiReady`
→ seulement alors le C++ commence à émettre.

## D11 — Drag & drop : HTML5 dans la page + octets via le bridge
La WebView2 livre les fichiers droppés à la page (File API) mais **jamais leur
chemin** (sandbox). Deux approches ont été essayées et abandonnées :
1. *Bande de dépôt native JUCE sous la WebView* — fonctionne mais UX médiocre
   (zone dédiée au lieu de toute la fenêtre).
2. *`RevokeDragDrop` sur les fenêtres enfants de la WebView pour laisser les
   drags remonter à l'éditeur JUCE* — **impossible** : ces fenêtres
   appartiennent au processus `msedgewebview2.exe`, et OLE interdit de
   désenregistrer la cible de drop d'un autre processus. Ne marchait pas dans FL.

Solution retenue : la page gère le drop en HTML5 (overlay de feedback inclus),
lit les octets (`File.arrayBuffer`), les envoie en base64 à la fonction native
`analyzeSampleData` ; le thread d'analyse les décode, reconstruit un fichier
temporaire (même nom, et les lecteurs qui exigent un vrai fichier — MP3 via
Windows Media — fonctionnent) et déroule l'analyse habituelle. Limite : 80 Mo
par drop (au-delà, message renvoyant vers le bouton Importer, qui n'a pas
cette limite). *Remise en cause : si JUCE expose un jour
`AllowExternalDrop(false)` avec remontée des drops au host.*
