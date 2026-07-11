#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

// Résultat immuable de l'analyse offline d'un sample. Publié par
// AnalysisEngine sous shared_ptr<const> : les lecteurs ne voient jamais un
// état partiel.
struct SampleAnalysis
{
    juce::String fileName;
    juce::String filePath;

    bool valid = false;
    juce::String error;

    double sampleRate = 0.0;
    int numChannels = 0;
    double durationSeconds = 0.0;

    // 0 si l'estimation a échoué (clip trop court, pas de rythme…).
    double bpm = 0.0;
    // Candidats par vraisemblance décroissante — expose l'ambiguïté ×2/÷2.
    std::vector<double> bpmCandidates;

    float peakDb = -120.0f;
    float rmsDb = -120.0f;
    // Percussivité : écart peak/RMS. Grand = percussif, petit = soutenu.
    float crestDb = 0.0f;
    // Brillance : centre de gravité du spectre moyen.
    double spectralCentroidHz = 0.0;

    // Énergie par classe de hauteur (0 = C … 11 = B), base de la détection de
    // tonalité — conservée pour comparer les profils (CLI) et pour l'UI.
    std::array<double, 12> chroma {};

    // Tonalité (voir KeyEstimator.h). keyValid = false si le contenu n'a pas
    // de matière harmonique exploitable.
    bool keyValid = false;
    int keyRootPitchClass = 0;
    bool keyIsMinor = false;
    juce::String keyName;
    juce::String keyCamelot;
    double keyStrength = 0.0;
    double keyMargin = 0.0;
};
