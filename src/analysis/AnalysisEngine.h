#pragma once

#include "KeyEstimator.h"
#include "LiveTap.h"
#include "SampleAnalyzer.h"

#include <atomic>
#include <memory>

// Tonalité estimée sur le flux live du DAW (chromagramme glissant).
struct LiveKeyState
{
    KeyResult key;
    Chroma chroma {};
    double seconds = 0.0;   // matière harmonique accumulée
};

// Thread d'analyse de fond. Deux responsabilités :
// - analyser les fichiers importés (au plus un en attente, le dernier gagne) ;
// - consommer le LiveTap et entretenir la tonalité live (publiée ~2×/s).
// Publie des snapshots immuables échangés atomiquement. Aucun contact direct
// avec le thread audio (le LiveTap fait tampon).
class AnalysisEngine final : private juce::Thread
{
public:
    explicit AnalysisEngine (LiveTap& tapToUse)
        : juce::Thread ("Winsight Analysis"),
          tap (tapToUse)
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

    std::shared_ptr<const LiveKeyState> getLiveKey() const
    {
        return liveKey.load (std::memory_order_acquire);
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
            wakeUp.wait (100);

            if (threadShouldExit())
                return;

            drainFileJobs();
            processLiveAudio();
        }
    }

    void drainFileJobs()
    {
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

    void processLiveAudio()
    {
        const auto sampleRate = tap.getSampleRate();

        if (sampleRate <= 0.0)
            return;

        if (! juce::approximatelyEqual (sampleRate, preparedSampleRate))
        {
            liveChromagram.prepare (sampleRate);
            preparedSampleRate = sampleRate;
        }

        float scratch[4096];
        while (true)
        {
            const auto numRead = tap.read (scratch, (int) std::size (scratch));
            if (numRead == 0)
                break;
            liveChromagram.push (scratch, numRead);
        }

        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastLivePublishMs < 500)
            return;
        lastLivePublishMs = now;

        auto state = std::make_shared<LiveKeyState>();
        state->key = estimateKey (liveChromagram.getChroma());
        state->chroma = liveChromagram.getChroma();
        state->seconds = liveChromagram.getSecondsAccumulated();
        liveKey.store (std::shared_ptr<const LiveKeyState> (std::move (state)),
                       std::memory_order_release);
    }

    LiveTap& tap;
    LiveChromagram liveChromagram;
    double preparedSampleRate = 0.0;
    juce::uint32 lastLivePublishMs = 0;

    juce::WaitableEvent wakeUp;

    juce::CriticalSection pendingLock;
    juce::File pendingFile;
    bool hasPending = false;

    std::atomic<bool> busy { false };
    std::atomic<std::shared_ptr<const SampleAnalysis>> latest;
    std::atomic<std::shared_ptr<const LiveKeyState>> liveKey;
};
