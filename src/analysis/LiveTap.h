#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <vector>

// Tap mono lock-free entre le thread audio (écrivain unique) et le thread
// d'analyse (lecteur unique). Le thread audio ne fait que downmixer et écrire
// dans un ring buffer préalloué — zéro allocation, zéro verrou. Si le lecteur
// est en retard, les échantillons excédentaires sont perdus : l'analyse est
// best-effort, l'audio n'attend jamais.
class LiveTap
{
public:
    LiveTap() = default;

    // Appelé depuis prepareToPlay (jamais concurrent de processBlock, garanti
    // par le host). Le SpinLock ne protège que contre le lecteur.
    void prepare (double newSampleRate, double capacitySeconds = 4.0)
    {
        const juce::SpinLock::ScopedLockType lock (readerLock);

        ready.store (false, std::memory_order_release);

        const auto capacity = juce::jmax (1024, (int) (newSampleRate * capacitySeconds));
        fifo.setTotalSize (capacity);
        buffer.assign ((size_t) capacity, 0.0f);

        sampleRate.store (newSampleRate, std::memory_order_release);
        ready.store (true, std::memory_order_release);
    }

    // Thread audio.
    void push (const juce::AudioBuffer<float>& block)
    {
        if (! ready.load (std::memory_order_acquire))
            return;

        const auto numSamples = block.getNumSamples();
        const auto numChannels = block.getNumChannels();

        if (numSamples <= 0 || numChannels <= 0)
            return;

        const auto scale = 1.0f / (float) numChannels;

        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo.prepareToWrite (numSamples, start1, size1, start2, size2);

        const auto writeRange = [&] (int start, int size, int sourceOffset)
        {
            for (int i = 0; i < size; ++i)
            {
                auto sum = 0.0f;
                for (int channel = 0; channel < numChannels; ++channel)
                    sum += block.getSample (channel, sourceOffset + i);

                buffer[(size_t) (start + i)] = sum * scale;
            }
        };

        writeRange (start1, size1, 0);
        writeRange (start2, size2, size1);
        fifo.finishedWrite (size1 + size2);
    }

    // Thread d'analyse. Retourne le nombre d'échantillons lus.
    int read (float* destination, int maxSamples)
    {
        const juce::SpinLock::ScopedTryLockType lock (readerLock);

        if (! lock.isLocked() || ! ready.load (std::memory_order_acquire))
            return 0;

        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        fifo.prepareToRead (maxSamples, start1, size1, start2, size2);

        std::copy_n (buffer.data() + start1, (size_t) size1, destination);
        std::copy_n (buffer.data() + start2, (size_t) size2, destination + size1);

        fifo.finishedRead (size1 + size2);
        return size1 + size2;
    }

    double getSampleRate() const
    {
        return sampleRate.load (std::memory_order_acquire);
    }

private:
    juce::AbstractFifo fifo { 1024 };
    std::vector<float> buffer;
    std::atomic<double> sampleRate { 0.0 };
    std::atomic<bool> ready { false };
    juce::SpinLock readerLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LiveTap)
};
