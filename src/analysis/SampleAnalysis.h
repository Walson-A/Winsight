#pragma once

#include <juce_core/juce_core.h>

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
};
