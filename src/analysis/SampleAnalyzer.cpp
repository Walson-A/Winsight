#include "SampleAnalyzer.h"
#include "KeyEstimator.h"

#include <MiniBpm.h>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

namespace
{

// Garde-fou mémoire : au-delà, on refuse plutôt que d'allouer des gigaoctets.
constexpr double maxDurationSeconds = 600.0;

std::vector<float> downmixToMono (const juce::AudioBuffer<float>& buffer)
{
    const auto numSamples = buffer.getNumSamples();
    const auto numChannels = buffer.getNumChannels();

    std::vector<float> mono ((size_t) numSamples, 0.0f);

    for (int channel = 0; channel < numChannels; ++channel)
    {
        const auto* data = buffer.getReadPointer (channel);
        for (int i = 0; i < numSamples; ++i)
            mono[(size_t) i] += data[i];
    }

    const auto scale = 1.0f / (float) numChannels;
    for (auto& sample : mono)
        sample *= scale;

    return mono;
}

double computeSpectralCentroid (const std::vector<float>& mono, double sampleRate)
{
    constexpr int order = 12;
    constexpr int size = 1 << order;
    constexpr int hop = size / 2;

    if ((int) mono.size() < size)
        return 0.0;

    juce::dsp::FFT fft (order);
    juce::dsp::WindowingFunction<float> window ((size_t) size,
                                                juce::dsp::WindowingFunction<float>::hann);

    std::vector<float> frame ((size_t) size * 2);
    double weightedSum = 0.0;
    double magnitudeSum = 0.0;

    for (size_t start = 0; start + size <= mono.size(); start += hop)
    {
        std::fill (frame.begin(), frame.end(), 0.0f);
        std::copy (mono.begin() + (long) start, mono.begin() + (long) start + size, frame.begin());

        window.multiplyWithWindowingTable (frame.data(), (size_t) size);
        fft.performFrequencyOnlyForwardTransform (frame.data());

        for (int bin = 1; bin <= size / 2; ++bin)
        {
            const double magnitude = frame[(size_t) bin];
            weightedSum += magnitude * (bin * sampleRate / size);
            magnitudeSum += magnitude;
        }
    }

    return magnitudeSum > 0.0 ? weightedSum / magnitudeSum : 0.0;
}

} // namespace

SampleAnalysis analyzeAudioFile (const juce::File& file)
{
    SampleAnalysis analysis;
    analysis.fileName = file.getFileName();
    analysis.filePath = file.getFullPathName();

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        analysis.error = "format audio non reconnu";
        return analysis;
    }

    analysis.sampleRate = reader->sampleRate;
    analysis.numChannels = (int) reader->numChannels;
    analysis.durationSeconds = (double) reader->lengthInSamples / reader->sampleRate;

    if (reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
    {
        analysis.error = "fichier vide";
        return analysis;
    }

    if (analysis.durationSeconds > maxDurationSeconds)
    {
        analysis.error = "fichier trop long (limite : 10 minutes)";
        return analysis;
    }

    juce::AudioBuffer<float> buffer ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buffer, 0, (int) reader->lengthInSamples, 0, true, true);

    const auto mono = downmixToMono (buffer);

    auto peak = 0.0f;
    auto sumSquares = 0.0;
    for (const auto sample : mono)
    {
        peak = juce::jmax (peak, std::abs (sample));
        sumSquares += (double) sample * sample;
    }
    const auto rms = (float) std::sqrt (sumSquares / (double) mono.size());

    analysis.peakDb = juce::Decibels::gainToDecibels (peak, -120.0f);
    analysis.rmsDb = juce::Decibels::gainToDecibels (rms, -120.0f);
    analysis.crestDb = analysis.peakDb - analysis.rmsDb;
    analysis.spectralCentroidHz = computeSpectralCentroid (mono, analysis.sampleRate);

    breakfastquay::MiniBPM estimator ((float) analysis.sampleRate);
    estimator.setBPMRange (55.0, 190.0);
    analysis.bpm = estimator.estimateTempoOfSamples (mono.data(), (int) mono.size());
    analysis.bpmCandidates = estimator.getTempoCandidates();

    analysis.chroma = computeChromagram (mono, analysis.sampleRate);
    const auto key = estimateKey (analysis.chroma);
    analysis.keyValid = key.valid;
    analysis.keyRootPitchClass = key.rootPitchClass;
    analysis.keyIsMinor = key.isMinor;
    analysis.keyName = key.name;
    analysis.keyCamelot = key.camelot;
    analysis.keyStrength = key.strength;
    analysis.keyMargin = key.margin;

    analysis.valid = true;
    return analysis;
}
