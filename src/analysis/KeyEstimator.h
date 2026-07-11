#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

// Détection de tonalité : chromagramme (énergie par classe de hauteur) puis
// corrélation de Pearson avec des profils de tonalité tournés sur les 12
// toniques × 2 modes. Approche identique à libKeyFinder/Essentia — voir
// docs/decisions.md (D5).

enum class ToneProfile
{
    keyfinder,   // profil « affiné » de libKeyFinder (Sha'ath révisé)
    krumhansl,   // profils cognitifs de Krumhansl-Schmuckler
    temperley,   // corpus classique (Temperley)
    shaath,      // Sha'ath original (musique populaire)
    edma,        // Faraldo et al., dérivé d'un corpus EDM
};

constexpr std::array<ToneProfile, 5> allToneProfiles {
    ToneProfile::keyfinder, ToneProfile::krumhansl, ToneProfile::temperley,
    ToneProfile::shaath, ToneProfile::edma,
};

juce::String toneProfileName (ToneProfile profile);

// Profil utilisé par le plugin (choisi sur les résultats du corpus —
// voir tests/run_mir_tests.py).
constexpr ToneProfile defaultToneProfile = ToneProfile::keyfinder;

// Index 0 = do (C), … 11 = si (B).
using Chroma = std::array<double, 12>;

struct KeyResult
{
    bool valid = false;
    int rootPitchClass = 0;
    bool isMinor = false;
    // Corrélation du meilleur candidat (−1..1) et écart avec le deuxième :
    // ensemble, ils donnent une idée de la confiance.
    double strength = 0.0;
    double margin = 0.0;
    juce::String name;      // « A min »
    juce::String camelot;   // « 8A »
};

// Chromagramme accumulé sur tout le buffer (55 Hz – 1,76 kHz).
// À appeler depuis un thread de fond : FFT sur l'ensemble du signal.
Chroma computeChromagram (const std::vector<float>& mono, double sampleRate);

KeyResult estimateKey (const Chroma& chroma, ToneProfile profile = defaultToneProfile);
