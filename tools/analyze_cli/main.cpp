// winsight-analyze : analyse un ou plusieurs fichiers audio et imprime le
// résultat en clé=valeur (une ligne vide entre fichiers). Sert de harnais de
// non-régression MIR — voir tests/run_mir_tests.py.

#include "analysis/SampleAnalyzer.h"

#include <iostream>

int main (int argc, char* argv[])
{
    if (argc < 2)
    {
        std::cout << "usage : winsight-analyze <fichier audio> [...]\n";
        return 2;
    }

    bool anyError = false;

    for (int i = 1; i < argc; ++i)
    {
        const auto file = juce::File::getCurrentWorkingDirectory()
                              .getChildFile (juce::String (argv[i]));

        const auto analysis = analyzeAudioFile (file);

        std::cout << "file=" << analysis.filePath << "\n"
                  << "valid=" << (analysis.valid ? 1 : 0) << "\n";

        if (! analysis.valid)
        {
            std::cout << "error=" << analysis.error << "\n\n";
            anyError = true;
            continue;
        }

        juce::StringArray candidates;
        for (const auto candidate : analysis.bpmCandidates)
            candidates.add (juce::String (candidate, 2));

        std::cout << "duration_s=" << juce::String (analysis.durationSeconds, 3) << "\n"
                  << "sample_rate=" << analysis.sampleRate << "\n"
                  << "channels=" << analysis.numChannels << "\n"
                  << "bpm=" << juce::String (analysis.bpm, 2) << "\n"
                  << "bpm_candidates=" << candidates.joinIntoString (",") << "\n"
                  << "peak_db=" << juce::String (analysis.peakDb, 1) << "\n"
                  << "rms_db=" << juce::String (analysis.rmsDb, 1) << "\n"
                  << "crest_db=" << juce::String (analysis.crestDb, 1) << "\n"
                  << "centroid_hz=" << juce::String (analysis.spectralCentroidHz, 0) << "\n\n";
    }

    return anyError ? 1 : 0;
}
