#pragma once

#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

class WinsightAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           public juce::FileDragAndDropTarget,
                                           private juce::Timer
{
public:
    explicit WinsightAudioProcessorEditor (WinsightAudioProcessor&);
    void resized() override;

    // Drop de fichiers sur toute la fenêtre : possible parce que le timer
    // désenregistre régulièrement les cibles de drop des fenêtres enfants de
    // la WebView2 (sinon elle avale les drops sans exposer les chemins au JS).
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragMove (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    void timerCallback() override;
    void openSampleChooser();
    void revokeWebViewDropTargets();
    void sendDragOverlay (bool active);

    juce::WebBrowserComponent::Options makeWebViewOptions();
    static std::optional<juce::WebBrowserComponent::Resource> lookUpResource (const juce::String& url);

    WinsightAudioProcessor& processorRef;

    // Positionné quand la page signale qu'elle est chargée (fonction native
    // uiReady). Émettre vers une page non chargée fige le DAW — voir
    // docs/ui-bridge.md.
    std::atomic<bool> uiReady { false };

    std::unique_ptr<juce::FileChooser> fileChooser;
    std::shared_ptr<const SampleAnalysis> lastEmittedAnalysis;

    int timerTicks = 0;
    bool dropTargetsRevoked = false;

    juce::WebBrowserComponent webView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WinsightAudioProcessorEditor)
};
