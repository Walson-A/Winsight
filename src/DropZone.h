#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Bande de dépôt native sous la WebView. Nécessaire parce que la WebView2
// capture les drops de fichiers sur toute sa surface sans exposer leur chemin
// au JavaScript — cette zone est la seule partie de l'éditeur que JUCE voit.
class DropZone final : public juce::Component,
                       public juce::FileDragAndDropTarget
{
public:
    std::function<void (const juce::File&)> onFileDropped;
    std::function<void()> onClick;

    DropZone()
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    static bool isSupportedAudioFile (const juce::File& file)
    {
        return file.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;wma");
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (const auto& path : files)
            if (isSupportedAudioFile (juce::File (path)))
                return true;

        return false;
    }

    void fileDragEnter (const juce::StringArray&, int, int) override
    {
        dragOver = true;
        repaint();
    }

    void fileDragExit (const juce::StringArray&) override
    {
        dragOver = false;
        repaint();
    }

    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dragOver = false;
        repaint();

        for (const auto& path : files)
        {
            const juce::File file (path);

            if (isSupportedAudioFile (file))
            {
                if (onFileDropped)
                    onFileDropped (file);
                return;
            }
        }
    }

    void mouseUp (const juce::MouseEvent& event) override
    {
        if (event.mouseWasClicked() && onClick)
            onClick();
    }

    void paint (juce::Graphics& g) override
    {
        // Couleurs alignées sur le thème de l'UI web (ui/src/style.css).
        const juce::Colour background { 0xff16161d };
        const juce::Colour border { 0xff32323f };
        const juce::Colour muted { 0xff9a9aad };
        const juce::Colour accent { 0xff8bd5ca };

        g.fillAll (background);

        const auto bounds = getLocalBounds().toFloat().reduced (8.0f, 6.0f);

        juce::Path outline;
        outline.addRoundedRectangle (bounds, 8.0f);

        juce::Path dashed;
        const float dashes[] = { 6.0f, 4.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);

        g.setColour (dragOver ? accent : border);
        g.fillPath (dashed);

        g.setColour (dragOver ? accent : muted);
        g.setFont (14.0f);
        g.drawText (dragOver
                        ? juce::String::fromUTF8 ("Relâche pour analyser")
                        : juce::String::fromUTF8 ("Glisse un sample ici (depuis FL ou l'Explorateur) — ou clique"),
                    bounds, juce::Justification::centred);
    }

private:
    bool dragOver = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DropZone)
};
