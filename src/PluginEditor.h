#pragma once

#include "DropZone.h"
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

class WinsightAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit WinsightAudioProcessorEditor (WinsightAudioProcessor&);
    void resized() override;

private:
    void timerCallback() override;
    void openSampleChooser();

    juce::WebBrowserComponent::Options makeWebViewOptions();
    static std::optional<juce::WebBrowserComponent::Resource> lookUpResource (const juce::String& url);

    WinsightAudioProcessor& processorRef;

    // Positionné quand la page signale qu'elle est chargée (fonction native
    // uiReady). Émettre vers une page non chargée fige le DAW — voir
    // docs/ui-bridge.md.
    std::atomic<bool> uiReady { false };

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::shared_ptr<const SampleAnalysis> lastEmittedAnalysis;

    juce::WebBrowserComponent webView;
    DropZone dropZone;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WinsightAudioProcessorEditor)
};
