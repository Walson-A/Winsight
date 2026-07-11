#include "PluginProcessor.h"
#include "PluginEditor.h"

WinsightAudioProcessor::WinsightAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void WinsightAudioProcessor::prepareToPlay (double sampleRate, int)
{
    liveTap.prepare (sampleRate);
}

void WinsightAudioProcessor::releaseResources()
{
}

bool WinsightAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void WinsightAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    // Passthrough : les canaux d'entrée ne sont jamais modifiés. Seuls
    // d'éventuels canaux de sortie surnuméraires sont mis à zéro.
    for (auto ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    transport.lastBlockMs.store (juce::Time::getMillisecondCounter(), std::memory_order_relaxed);

    bool gotHostInfo = false;

    if (auto* head = getPlayHead())
    {
        if (const auto position = head->getPosition())
        {
            if (const auto bpm = position->getBpm())
            {
                transport.bpm.store (*bpm, std::memory_order_relaxed);
                gotHostInfo = true;
            }

            if (const auto timeSig = position->getTimeSignature())
            {
                transport.timeSigNumerator.store (timeSig->numerator, std::memory_order_relaxed);
                transport.timeSigDenominator.store (timeSig->denominator, std::memory_order_relaxed);
            }

            transport.isPlaying.store (position->getIsPlaying(), std::memory_order_relaxed);
        }
    }

    transport.hasHostInfo.store (gotHostInfo, std::memory_order_relaxed);

    liveTap.push (buffer);
}

juce::AudioProcessorEditor* WinsightAudioProcessor::createEditor()
{
    return new WinsightAudioProcessorEditor (*this);
}

void WinsightAudioProcessor::getStateInformation (juce::MemoryBlock&)
{
}

void WinsightAudioProcessor::setStateInformation (const void*, int)
{
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WinsightAudioProcessor();
}
