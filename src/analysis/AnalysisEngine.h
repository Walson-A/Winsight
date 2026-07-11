#pragma once

#include "SampleAnalyzer.h"

#include <atomic>
#include <memory>

// Thread d'analyse de fond : reçoit des fichiers à analyser (au plus un en
// attente, le dernier gagne) et publie le résultat sous forme de snapshot
// immuable échangé atomiquement. Aucun contact avec le thread audio.
class AnalysisEngine final : private juce::Thread
{
public:
    AnalysisEngine() : juce::Thread ("Winsight Analysis")
    {
        startThread();
    }

    ~AnalysisEngine() override
    {
        signalThreadShouldExit();
        wakeUp.signal();
        stopThread (5000);
    }

    // Appelable depuis le thread message. Écrase une éventuelle demande en
    // attente : analyser le dernier fichier choisi est le seul besoin.
    void analyzeFile (const juce::File& file)
    {
        {
            const juce::ScopedLock lock (pendingLock);
            pendingFile = file;
            hasPending = true;
        }
        busy.store (true, std::memory_order_relaxed);
        wakeUp.signal();
    }

    std::shared_ptr<const SampleAnalysis> getLatest() const
    {
        return latest.load (std::memory_order_acquire);
    }

    bool isBusy() const
    {
        return busy.load (std::memory_order_relaxed);
    }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            wakeUp.wait (-1);

            for (;;)
            {
                if (threadShouldExit())
                    return;

                juce::File file;

                {
                    const juce::ScopedLock lock (pendingLock);
                    if (! hasPending)
                        break;
                    file = pendingFile;
                    hasPending = false;
                }

                auto result = std::make_shared<const SampleAnalysis> (analyzeAudioFile (file));
                latest.store (std::move (result), std::memory_order_release);
            }

            busy.store (false, std::memory_order_relaxed);
        }
    }

    juce::WaitableEvent wakeUp;

    juce::CriticalSection pendingLock;
    juce::File pendingFile;
    bool hasPending = false;

    std::atomic<bool> busy { false };
    std::atomic<std::shared_ptr<const SampleAnalysis>> latest;
};
