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
            hasPendingData = false;
        }
        busy.store (true, std::memory_order_relaxed);
        wakeUp.signal();
    }

    // Contenu d'un fichier déposé sur la page (base64) : la WebView2 ne donne
    // pas le chemin des fichiers droppés au JS, seulement leurs octets. Le
    // décodage et l'écriture en fichier temporaire se font sur ce thread.
    void analyzeEncodedData (const juce::String& fileName, const juce::String& base64)
    {
        {
            const juce::ScopedLock lock (pendingLock);
            pendingDataName = fileName;
            pendingDataBase64 = base64;
            hasPendingData = true;
            hasPending = false;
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
            juce::String dataName, dataBase64;
            bool isDataJob = false;

            {
                const juce::ScopedLock lock (pendingLock);
                if (! hasPending && ! hasPendingData)
                    break;

                if (hasPendingData)
                {
                    isDataJob = true;
                    dataName = std::move (pendingDataName);
                    dataBase64 = std::move (pendingDataBase64);
                    hasPendingData = false;
                }
                else
                {
                    file = pendingFile;
                    hasPending = false;
                }
            }

            if (isDataJob)
                file = writeDroppedDataToTempFile (dataName, dataBase64);

            auto result = std::make_shared<const SampleAnalysis> (analyzeAudioFile (file));
            latest.store (std::move (result), std::memory_order_release);
        }

        busy.store (false, std::memory_order_relaxed);
    }

    // Reconstruit le fichier déposé dans le dossier temporaire (même nom →
    // même affichage, et les lecteurs qui exigent un vrai fichier, comme le
    // MP3 via Windows Media, fonctionnent). Retourne un fichier invalide en
    // cas d'échec de décodage — l'analyse produira une erreur propre.
    static juce::File writeDroppedDataToTempFile (const juce::String& fileName,
                                                  const juce::String& base64)
    {
        auto directory = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("Winsight").getChildFile ("dropped");
        directory.deleteRecursively();
        directory.createDirectory();

        auto target = directory.getChildFile (juce::File::createLegalFileName (fileName));

        juce::MemoryOutputStream decoded;
        if (! juce::Base64::convertFromBase64 (decoded, base64))
            return {};

        if (! target.replaceWithData (decoded.getData(), decoded.getDataSize()))
            return {};

        return target;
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
    juce::String pendingDataName;
    juce::String pendingDataBase64;
    bool hasPendingData = false;

    std::atomic<bool> busy { false };
    std::atomic<std::shared_ptr<const SampleAnalysis>> latest;
    std::atomic<std::shared_ptr<const LiveKeyState>> liveKey;
};
