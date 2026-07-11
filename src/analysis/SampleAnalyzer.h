#pragma once

#include "SampleAnalysis.h"

// Analyse bloquante d'un fichier audio (décodage + BPM + stats). Pur et sans
// état : utilisé par AnalysisEngine (plugin) et par tools/analyze_cli.
// À appeler depuis un thread de fond, jamais depuis le thread audio.
SampleAnalysis analyzeAudioFile (const juce::File& file);
