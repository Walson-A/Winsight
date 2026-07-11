#pragma once

#include <atomic>
#include <juce_core/juce_core.h>

// État transport lu depuis le playhead du host, écrit uniquement par le thread
// audio (un écrivain), lu par le thread message. Des atomics relâchés
// suffisent : chaque champ est cohérent individuellement et l'UI tolère un
// mélange transitoire entre deux blocs.
struct HostTransport
{
    std::atomic<double>       bpm { 0.0 };
    std::atomic<int>          timeSigNumerator { 4 };
    std::atomic<int>          timeSigDenominator { 4 };
    std::atomic<bool>         isPlaying { false };
    std::atomic<bool>         hasHostInfo { false };
    std::atomic<juce::uint32> lastBlockMs { 0 };

    // Vrai si processBlock a tourné récemment. Sert à détecter le « smart
    // disable » de FL Studio (le host cesse d'appeler le plugin).
    bool isAudioActive() const
    {
        return juce::Time::getMillisecondCounter() - lastBlockMs.load (std::memory_order_relaxed) < 1000;
    }
};
