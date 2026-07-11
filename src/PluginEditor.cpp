#include "PluginEditor.h"

#include <map>

#if WINSIGHT_HAS_EMBEDDED_UI
 #include "BinaryData.h"
#endif

namespace
{

const char* mimeForExtension (const juce::String& extension)
{
    static const std::map<juce::String, const char*> mimes {
        { "html",  "text/html" },
        { "js",    "text/javascript" },
        { "mjs",   "text/javascript" },
        { "css",   "text/css" },
        { "json",  "application/json" },
        { "map",   "application/json" },
        { "svg",   "image/svg+xml" },
        { "png",   "image/png" },
        { "ico",   "image/vnd.microsoft.icon" },
        { "woff2", "font/woff2" },
    };

    if (auto it = mimes.find (extension.toLowerCase()); it != mimes.end())
        return it->second;

    return "application/octet-stream";
}

#if WINSIGHT_HAS_EMBEDDED_UI

std::optional<juce::WebBrowserComponent::Resource> lookUpEmbeddedResource (const juce::String& path)
{
    static juce::ZipFile zip { std::make_unique<juce::MemoryInputStream> (BinaryData::ui_zip, BinaryData::ui_zipSize, false) };

    for (int i = 0; i < zip.getNumEntries(); ++i)
    {
        // Selon l'outil qui a produit le zip, les entrées peuvent être
        // préfixées par "./" ou utiliser des antislashs.
        const auto name = zip.getEntry (i)->filename
                              .replaceCharacter ('\\', '/')
                              .trimCharactersAtStart ("./");

        if (name != path)
            continue;

        std::unique_ptr<juce::InputStream> stream { zip.createStreamForEntry (i) };

        if (stream == nullptr)
            return std::nullopt;

        juce::MemoryBlock block;
        stream->readIntoMemoryBlock (block);

        std::vector<std::byte> data (block.getSize());
        std::memcpy (data.data(), block.getData(), block.getSize());

        return juce::WebBrowserComponent::Resource {
            std::move (data),
            mimeForExtension (path.fromLastOccurrenceOf (".", false, false))
        };
    }

    return std::nullopt;
}

#else

std::optional<juce::WebBrowserComponent::Resource> lookUpFallbackResource (const juce::String& path)
{
    if (path != "index.html")
        return std::nullopt;

    static constexpr const char* fallbackHtml = R"(<!doctype html>
<html lang="fr"><head><meta charset="utf-8"><title>Winsight</title>
<style>body{margin:0;display:grid;place-items:center;min-height:100vh;background:#16161d;
color:#e8e8ef;font-family:system-ui,sans-serif}main{text-align:center}code{color:#8bd5ca}</style>
</head><body><main><h1>Winsight</h1>
<p>UI non embarqu&eacute;e dans ce build.</p>
<p>Builder l'UI (<code>scripts/build-ui.ps1</code>) puis reconfigurer CMake,<br>
ou builder avec <code>-DWINSIGHT_USE_DEV_SERVER=ON</code> et lancer <code>npm run dev</code>.</p>
</main></body></html>)";

    const auto* text = fallbackHtml;
    const auto length = std::strlen (text);

    std::vector<std::byte> data (length);
    std::memcpy (data.data(), text, length);

    return juce::WebBrowserComponent::Resource { std::move (data), "text/html" };
}

#endif

std::optional<juce::String> devServerOrigin()
{
#ifdef WINSIGHT_DEV_SERVER_URL
    return juce::URL (WINSIGHT_DEV_SERVER_URL).getOrigin();
#else
    return std::nullopt;
#endif
}

// Chromagramme normalisé (max = 1) prêt pour l'affichage en barres.
juce::var chromaToVar (const std::array<double, 12>& chroma)
{
    auto maxValue = 0.0;
    for (const auto value : chroma)
        maxValue = juce::jmax (maxValue, value);

    juce::Array<juce::var> values;
    for (const auto value : chroma)
        values.add (maxValue > 0.0 ? value / maxValue : 0.0);

    return values;
}

juce::var analysisToVar (const SampleAnalysis& analysis)
{
    auto* obj = new juce::DynamicObject();
    obj->setProperty ("fileName", analysis.fileName);
    obj->setProperty ("valid", analysis.valid);
    obj->setProperty ("error", analysis.error);
    obj->setProperty ("sampleRate", analysis.sampleRate);
    obj->setProperty ("numChannels", analysis.numChannels);
    obj->setProperty ("durationSeconds", analysis.durationSeconds);
    obj->setProperty ("bpm", analysis.bpm);

    juce::Array<juce::var> candidates;
    for (const auto candidate : analysis.bpmCandidates)
        candidates.add (candidate);
    obj->setProperty ("bpmCandidates", candidates);

    obj->setProperty ("peakDb", analysis.peakDb);
    obj->setProperty ("rmsDb", analysis.rmsDb);
    obj->setProperty ("crestDb", analysis.crestDb);
    obj->setProperty ("spectralCentroidHz", analysis.spectralCentroidHz);

    obj->setProperty ("chroma", chromaToVar (analysis.chroma));
    obj->setProperty ("keyValid", analysis.keyValid);
    obj->setProperty ("keyRoot", analysis.keyValid ? analysis.keyRootPitchClass : -1);
    obj->setProperty ("keyName", analysis.keyName);
    obj->setProperty ("keyCamelot", analysis.keyCamelot);
    obj->setProperty ("keyStrength", analysis.keyStrength);
    obj->setProperty ("keyMargin", analysis.keyMargin);
    return juce::var (obj);
}

} // namespace

WinsightAudioProcessorEditor::WinsightAudioProcessorEditor (WinsightAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      webView (makeWebViewOptions())
{
    addAndMakeVisible (webView);

#ifdef WINSIGHT_DEV_SERVER_URL
    webView.goToURL (WINSIGHT_DEV_SERVER_URL);
#else
    webView.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
#endif

    setResizable (true, true);
    setResizeLimits (720, 480, 1600, 1000);
    setSize (960, 640);

    startTimerHz (15);
}

void WinsightAudioProcessorEditor::resized()
{
    webView.setBounds (getLocalBounds());
}

void WinsightAudioProcessorEditor::openSampleChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        juce::String::fromUTF8 ("Choisir un sample à analyser"),
        juce::File {},
        "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.wma");

    fileChooser->launchAsync (
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& chooser)
        {
            const auto file = chooser.getResult();
            if (file.existsAsFile())
                processorRef.getAnalysisEngine().analyzeFile (file);
        });
}

void WinsightAudioProcessorEditor::timerCallback()
{
    if (! uiReady.load (std::memory_order_relaxed))
        return;

    const auto& transport = processorRef.getTransport();

    auto* state = new juce::DynamicObject();
    state->setProperty ("bpm", transport.bpm.load (std::memory_order_relaxed));
    state->setProperty ("timeSigNumerator", transport.timeSigNumerator.load (std::memory_order_relaxed));
    state->setProperty ("timeSigDenominator", transport.timeSigDenominator.load (std::memory_order_relaxed));
    state->setProperty ("isPlaying", transport.isPlaying.load (std::memory_order_relaxed));
    state->setProperty ("hasHostInfo", transport.hasHostInfo.load (std::memory_order_relaxed));
    state->setProperty ("audioActive", transport.isAudioActive());
    state->setProperty ("analysisBusy", processorRef.getAnalysisEngine().isBusy());

    const auto live = processorRef.getAnalysisEngine().getLiveKey();
    const auto hasLiveKey = live != nullptr && live->key.valid;
    state->setProperty ("liveKeyValid", hasLiveKey);
    state->setProperty ("liveKeyName", hasLiveKey ? live->key.name : juce::String());
    state->setProperty ("liveKeyCamelot", hasLiveKey ? live->key.camelot : juce::String());
    state->setProperty ("liveKeyStrength", hasLiveKey ? live->key.strength : 0.0);
    state->setProperty ("liveKeyMargin", hasLiveKey ? live->key.margin : 0.0);
    state->setProperty ("liveKeySeconds", live != nullptr ? live->seconds : 0.0);
    state->setProperty ("liveKeyRoot", hasLiveKey ? live->key.rootPitchClass : -1);
    state->setProperty ("liveChroma", live != nullptr ? chromaToVar (live->chroma) : juce::var());

    webView.emitEventIfBrowserIsVisible ("transport", juce::var (state));

    // Nouveau snapshot d'analyse ? (identité du pointeur = version ; à la
    // réouverture de l'éditeur, lastEmittedAnalysis est nul → réhydratation.)
    if (auto analysis = processorRef.getAnalysisEngine().getLatest();
        analysis != nullptr && analysis != lastEmittedAnalysis)
    {
        lastEmittedAnalysis = analysis;
        webView.emitEventIfBrowserIsVisible ("analysis", analysisToVar (*analysis));
    }
}

juce::WebBrowserComponent::Options WinsightAudioProcessorEditor::makeWebViewOptions()
{
    auto userDataFolder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("Winsight")
                              .getChildFile ("WebView2");
    userDataFolder.createDirectory();

    return juce::WebBrowserComponent::Options {}
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
                                     .withUserDataFolder (userDataFolder)
                                     .withStatusBarDisabled())
        .withNativeIntegrationEnabled()
        .withResourceProvider (lookUpResource, devServerOrigin())
        .withNativeFunction ("getPluginInfo",
                             [] (const juce::Array<juce::var>&,
                                 juce::WebBrowserComponent::NativeFunctionCompletion complete)
                             {
                                 auto* info = new juce::DynamicObject();
                                 info->setProperty ("name", JucePlugin_Name);
                                 info->setProperty ("version", JucePlugin_VersionString);
                                 complete (juce::var (info));
                             })
        .withNativeFunction ("uiReady",
                             [this] (const juce::Array<juce::var>&,
                                     juce::WebBrowserComponent::NativeFunctionCompletion complete)
                             {
                                 uiReady.store (true, std::memory_order_relaxed);
                                 complete (true);
                             })
        .withNativeFunction ("importSample",
                             [this] (const juce::Array<juce::var>&,
                                     juce::WebBrowserComponent::NativeFunctionCompletion complete)
                             {
                                 openSampleChooser();
                                 complete (true);
                             })
        // Drop HTML5 : la page n'a pas accès aux chemins des fichiers
        // déposés (sandbox WebView2), elle envoie donc leur contenu.
        .withNativeFunction ("analyzeSampleData",
                             [this] (const juce::Array<juce::var>& args,
                                     juce::WebBrowserComponent::NativeFunctionCompletion complete)
                             {
                                 if (args.size() < 2)
                                 {
                                     complete (false);
                                     return;
                                 }

                                 processorRef.getAnalysisEngine().analyzeEncodedData (
                                     args[0].toString(), args[1].toString());
                                 complete (true);
                             });
}

std::optional<juce::WebBrowserComponent::Resource> WinsightAudioProcessorEditor::lookUpResource (const juce::String& url)
{
    const auto path = url == "/" ? juce::String ("index.html")
                                 : url.fromFirstOccurrenceOf ("/", false, false);

#if WINSIGHT_HAS_EMBEDDED_UI
    return lookUpEmbeddedResource (path);
#else
    return lookUpFallbackResource (path);
#endif
}
