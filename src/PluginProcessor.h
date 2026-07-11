#pragma once

#include "HostTransport.h"
#include "analysis/AnalysisEngine.h"
#include "analysis/LiveTap.h"

#include <juce_audio_processors/juce_audio_processors.h>

// Winsight est un analyseur : le signal audio ressort strictement inchangé.
// processBlock ne doit jamais écrire dans les canaux d'entrée, ni allouer,
// ni prendre de verrou.
class WinsightAudioProcessor final : public juce::AudioProcessor
{
public:
    WinsightAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }

    const juce::String getName() const override            { return JucePlugin_Name; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }
    double getTailLengthSeconds() const override           { return 0.0; }

    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    const HostTransport& getTransport() const   { return transport; }
    AnalysisEngine& getAnalysisEngine()         { return analysisEngine; }

private:
    HostTransport transport;
    // Déclaré avant analysisEngine : l'engine garde une référence sur le tap.
    LiveTap liveTap;
    AnalysisEngine analysisEngine { liveTap };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WinsightAudioProcessor)
};
