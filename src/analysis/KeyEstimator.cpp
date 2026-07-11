#include "KeyEstimator.h"

#include <juce_dsp/juce_dsp.h>

#include <cmath>
#include <cstring>

namespace
{

struct ProfilePair
{
    std::array<double, 12> major;
    std::array<double, 12> minor;
};

// Constantes reprises telles quelles des sources de référence :
// - keyfinder : mixxxdj/libKeyFinder src/constants.cpp (MAJOR/MINOR_PROFILE)
// - krumhansl, temperley, shaath, edma : MTG/essentia
//   src/algorithms/tonal/key.cpp (profileTypes / profileTypesWithOther)
// Index 0 = tonique.
const ProfilePair& getProfile (ToneProfile profile)
{
    static const ProfilePair keyfinder {
        { 7.23900502618145225142, 3.50351166725158691406, 3.58445177536649417505,
          2.84511816478676315967, 5.81898892118549859731, 4.55865057415321039969,
          2.44778850545506543313, 6.99473192146829525484, 3.39106613673504853068,
          4.55614256655143456953, 4.07392666663523606019, 4.45932757378886890365 },
        { 7.00255045060284420089, 3.14360279015996679775, 4.35904319714962529275,
          5.40418120718934069657, 3.67234420879306133756, 4.08971184917797891956,
          3.90791435991553992579, 6.19960288562316463867, 3.63424625625277419871,
          2.87241191079875557435, 5.35467999794542670600, 3.83242038595048351013 },
    };
    static const ProfilePair krumhansl {
        { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 },
        { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 },
    };
    static const ProfilePair temperley {
        { 5.0, 2.0, 3.5, 2.0, 4.5, 4.0, 2.0, 4.5, 2.0, 3.5, 1.5, 4.0 },
        { 5.0, 2.0, 3.5, 4.5, 2.0, 4.0, 2.0, 4.5, 3.5, 2.0, 1.5, 4.0 },
    };
    static const ProfilePair shaath {
        { 6.6, 2.0, 3.5, 2.3, 4.6, 4.0, 2.5, 5.2, 2.4, 3.7, 2.3, 3.4 },
        { 6.5, 2.7, 3.5, 5.4, 2.6, 3.5, 2.5, 5.2, 4.0, 2.7, 4.3, 3.2 },
    };
    static const ProfilePair edma {
        { 1.00, 0.29, 0.50, 0.40, 0.60, 0.56, 0.32, 0.80, 0.31, 0.45, 0.42, 0.39 },
        { 1.00, 0.31, 0.44, 0.58, 0.33, 0.49, 0.29, 0.78, 0.43, 0.29, 0.53, 0.32 },
    };

    switch (profile)
    {
        case ToneProfile::krumhansl: return krumhansl;
        case ToneProfile::temperley: return temperley;
        case ToneProfile::shaath:    return shaath;
        case ToneProfile::edma:      return edma;
        case ToneProfile::keyfinder: break;
    }
    return keyfinder;
}

// Corrélation de Pearson entre le chromagramme et le profil tourné pour que
// sa tonique tombe sur `root`.
double correlate (const Chroma& chroma, const std::array<double, 12>& profile, int root)
{
    double meanX = 0.0, meanY = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        meanX += chroma[(size_t) i];
        meanY += profile[(size_t) i];
    }
    meanX /= 12.0;
    meanY /= 12.0;

    double num = 0.0, denX = 0.0, denY = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        const auto x = chroma[(size_t) i] - meanX;
        const auto y = profile[(size_t) ((i - root + 12) % 12)] - meanY;
        num += x * y;
        denX += x * x;
        denY += y * y;
    }

    const auto den = std::sqrt (denX * denY);
    return den > 0.0 ? num / den : 0.0;
}

constexpr double minChromaFrequency = 55.0;    // A1
constexpr double maxChromaFrequency = 1760.0;  // A6

// Résolution FFT adaptée au sample rate pour garder ~5 Hz par bin (les
// demi-tons graves sont serrés : ~3 Hz autour de 55 Hz).
int chromaFftOrder (double sampleRate)
{
    return sampleRate >= 88200.0 ? 15 : sampleRate >= 50000.0 ? 14 : 13;
}

// Replie les magnitudes d'une transformée (moitié positive) sur les 12
// classes de hauteur.
void accumulateBinsIntoChroma (const float* magnitudes, int fftSize, double sampleRate, Chroma& chroma)
{
    for (int bin = 1; bin <= fftSize / 2; ++bin)
    {
        const auto frequency = bin * sampleRate / fftSize;
        if (frequency < minChromaFrequency)
            continue;
        if (frequency > maxChromaFrequency)
            break;

        const auto midi = 69.0 + 12.0 * std::log2 (frequency / 440.0);
        const auto pitchClass = ((int) std::llround (midi) % 12 + 12) % 12;
        chroma[(size_t) pitchClass] += (double) magnitudes[(size_t) bin];
    }
}

constexpr const char* pitchNames[12] = { "C", "C#", "D", "D#", "E", "F",
                                         "F#", "G", "G#", "A", "A#", "B" };

// Roue de Camelot, indexée par classe de hauteur (0 = C).
constexpr const char* camelotMinor[12] = { "5A", "12A", "7A", "2A", "9A", "4A",
                                           "11A", "6A", "1A", "8A", "3A", "10A" };
constexpr const char* camelotMajor[12] = { "8B", "3B", "10B", "5B", "12B", "7B",
                                           "2B", "9B", "4B", "11B", "6B", "1B" };

} // namespace

juce::String toneProfileName (ToneProfile profile)
{
    switch (profile)
    {
        case ToneProfile::keyfinder: return "keyfinder";
        case ToneProfile::krumhansl: return "krumhansl";
        case ToneProfile::temperley: return "temperley";
        case ToneProfile::shaath:    return "shaath";
        case ToneProfile::edma:      return "edma";
    }
    return "keyfinder";
}

Chroma computeChromagram (const std::vector<float>& mono, double sampleRate)
{
    Chroma chroma {};

    if (sampleRate <= 0.0)
        return chroma;

    const auto order = chromaFftOrder (sampleRate);
    const auto size = 1 << order;
    const auto hop = size / 2;

    if ((int) mono.size() < size)
        return chroma;

    juce::dsp::FFT fft (order);
    juce::dsp::WindowingFunction<float> window ((size_t) size,
                                                juce::dsp::WindowingFunction<float>::hann);

    std::vector<float> frame ((size_t) size * 2);

    for (size_t start = 0; start + (size_t) size <= mono.size(); start += (size_t) hop)
    {
        std::fill (frame.begin(), frame.end(), 0.0f);
        std::copy (mono.begin() + (long) start, mono.begin() + (long) start + size, frame.begin());

        window.multiplyWithWindowingTable (frame.data(), (size_t) size);
        fft.performFrequencyOnlyForwardTransform (frame.data());

        accumulateBinsIntoChroma (frame.data(), size, sampleRate, chroma);
    }

    return chroma;
}

void LiveChromagram::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;

    const auto order = chromaFftOrder (sampleRate);
    fftSize = 1 << order;
    hop = fftSize / 2;
    writePos = 0;
    secondsAccumulated = 0.0;
    chroma.fill (0.0);

    // Constante de temps ~12 s : le chromagramme « oublie » progressivement
    // les sections précédentes du morceau.
    frameDecay = std::exp (-(hop / sampleRate) / 12.0);

    fft = std::make_unique<juce::dsp::FFT> (order);
    window = std::make_unique<juce::dsp::WindowingFunction<float>> (
        (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann);

    ring.assign ((size_t) fftSize, 0.0f);
    frame.assign ((size_t) fftSize * 2, 0.0f);
}

void LiveChromagram::reset()
{
    writePos = 0;
    secondsAccumulated = 0.0;
    chroma.fill (0.0);
}

void LiveChromagram::push (const float* samples, int numSamples)
{
    if (fft == nullptr)
        return;

    int index = 0;

    while (index < numSamples)
    {
        const auto toCopy = juce::jmin (numSamples - index, fftSize - writePos);
        std::copy_n (samples + index, (size_t) toCopy, ring.begin() + writePos);
        writePos += toCopy;
        index += toCopy;

        if (writePos == fftSize)
        {
            processWindow();
            std::memmove (ring.data(), ring.data() + hop,
                          sizeof (float) * (size_t) (fftSize - hop));
            writePos = fftSize - hop;
        }
    }
}

void LiveChromagram::processWindow()
{
    auto sumSquares = 0.0;
    for (const auto sample : ring)
        sumSquares += (double) sample * sample;

    // Fenêtre quasi silencieuse (< ~-60 dB RMS) : on n'apprend rien et on ne
    // décroît pas — la dernière tonalité estimée persiste à l'arrêt.
    if (std::sqrt (sumSquares / (double) fftSize) < 1.0e-3)
        return;

    std::fill (frame.begin(), frame.end(), 0.0f);
    std::copy (ring.begin(), ring.end(), frame.begin());

    window->multiplyWithWindowingTable (frame.data(), (size_t) fftSize);
    fft->performFrequencyOnlyForwardTransform (frame.data());

    for (auto& value : chroma)
        value *= frameDecay;

    accumulateBinsIntoChroma (frame.data(), fftSize, sampleRate, chroma);

    secondsAccumulated = juce::jmin (999.0, secondsAccumulated + hop / sampleRate);
}

KeyResult estimateKey (const Chroma& chroma, ToneProfile profile)
{
    KeyResult result;

    auto total = 0.0;
    for (const auto value : chroma)
        total += value;

    if (total <= 0.0)
        return result;

    const auto& profiles = getProfile (profile);

    double best = -2.0, secondBest = -2.0;

    for (int root = 0; root < 12; ++root)
    {
        for (const bool minor : { false, true })
        {
            const auto score = correlate (chroma, minor ? profiles.minor : profiles.major, root);

            if (score > best)
            {
                secondBest = best;
                best = score;
                result.rootPitchClass = root;
                result.isMinor = minor;
            }
            else if (score > secondBest)
            {
                secondBest = score;
            }
        }
    }

    result.valid = true;
    result.strength = best;
    result.margin = best - secondBest;
    result.name = juce::String (pitchNames[result.rootPitchClass])
                  + (result.isMinor ? " min" : " maj");
    result.camelot = result.isMinor ? camelotMinor[result.rootPitchClass]
                                    : camelotMajor[result.rootPitchClass];
    return result;
}
