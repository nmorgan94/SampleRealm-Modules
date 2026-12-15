// The page side of these names is web/plugin/pluginBackend.ts
#include <samplerealm/BuildCommit.h>
#include <samplerealm/UiInfoJson.h>
#include <WebUIData.h>

#if JUCE_MAC
 #import <Foundation/Foundation.h>
#endif

namespace
{
    const char* mimeTypeFor (const juce::String& fileName)
    {
        static const std::unordered_map<juce::String, const char*> types {
            { "html", "text/html" },
            { "js",   "text/javascript" },
            { "css",  "text/css" },
            { "ttf",  "font/ttf" },
            { "woff2", "font/woff2" },
            { "svg",  "image/svg+xml" },
            { "png",  "image/png" },
            { "json", "application/json" }
        };

        const auto it = types.find (fileName.fromLastOccurrenceOf (".", false, false).toLowerCase());
        return it != types.end() ? it->second : "application/octet-stream";
    }

    std::vector<std::byte> readAll (juce::InputStream& stream)
    {
        std::vector<std::byte> bytes (static_cast<size_t> (stream.getTotalLength()));
        stream.read (bytes.data(), static_cast<int> (bytes.size()));
        return bytes;
    }

    struct SinglePageBrowser final : juce::WebBrowserComponent
    {
        using WebBrowserComponent::WebBrowserComponent;

        bool pageAboutToLoad (const juce::String& newURL) override
        {
            return newURL == getResourceProviderRoot();
        }
    };

    juce::var toVar (const juce::String& name, const juce::String& category, bool isFactory)
    {
        auto entry = std::make_unique<juce::DynamicObject>();
        entry->setProperty ("name", name);
        entry->setProperty ("category", category);
        entry->setProperty ("isFactory", isFactory);
        return juce::var (entry.release());
    }

    juce::var presetStatus (const PresetManager& presets)
    {
        const auto current = presets.getCurrent();
        auto status = std::make_unique<juce::DynamicObject>();
        status->setProperty ("current", toVar (current.name, current.category, current.isFactory));
        status->setProperty ("modified", presets.isModified());
        return juce::var (status.release());
    }

    std::optional<PresetManager::Preset> findPreset (const PresetManager& presets, const juce::var& entry)
    {
        return presets.find (entry["name"].toString(), entry["isFactory"]);
    }

    // The Mac web view is white until the page draws, and JUCE has no option for it
    void hideMacWebViewBackground ([[maybe_unused]] juce::WebBrowserComponent& browser)
    {
       #if JUCE_MAC
        [macWebView (browser) setValue: @NO forKey: @"drawsBackground"];
       #endif
    }
}

//==============================================================================
WebViewEditor::WebViewEditor (juce::AudioProcessor& pluginProcessor, const Plugin& pluginToShow)
    : AudioProcessorEditor (&pluginProcessor),
      plugin (pluginToShow),
      uiZipStream (WebUIData::WebUI_zip, static_cast<size_t> (WebUIData::WebUI_zipSize), false)
{
    // A slider relay carries every kind: a toggle is 0 or 1 in steps of 1
    for (const auto* spec : plugin.specs)
        relays.push_back (std::make_unique<juce::WebSliderRelay> (spec->id));

    if (plugin.presets != nullptr)
        lastPresetChange = plugin.presets->getChangeCounter();

   #if JUCE_MODULE_AVAILABLE_activation
    if (plugin.activation != nullptr)
    {
        activation = std::make_unique<ActivationActions> (*plugin.activation);
        activationBarShowing = activation->needsActivation();
    }
   #endif

   #if JUCE_MODULE_AVAILABLE_updates
    // Starts the check that is due
    if (plugin.updates != nullptr && plugin.updates->isConfigured())
    {
        updateActions = std::make_unique<UpdateActions> (*plugin.updates);
        updateActions->onChange = [this] { updateStatusUnsent = true; };
    }
   #endif

    browser = std::make_unique<SinglePageBrowser> (createOptions());
    hideMacWebViewBackground (*browser);
    // JUCE's browser calls itself opaque, and nothing of the editor is painted under an opaque child:
    // until the page draws, the host's window would show through
    browser->setOpaque (false);

    for (size_t i = 0; i < relays.size(); ++i)
    {
        auto* parameter = plugin.parameters.getParameter (plugin.specs[i]->id);

        // Every spec needs its parameter
        jassert (parameter != nullptr);

        if (parameter != nullptr)
            attachments.push_back (std::make_unique<juce::WebSliderParameterAttachment> (*parameter, *relays[i], nullptr));
    }

    // Drop anything played while no meter was showing
    if (plugin.meter != nullptr)
        plugin.meter->reset();

    addAndMakeVisible (*browser);

    if (plugin.makeOverlay != nullptr)
        overlay = plugin.makeOverlay();

    if (overlay != nullptr)
    {
        addChildComponent (*overlay);
        overlay->addComponentListener (this);
        browser->setVisible (! overlay->isVisible());
    }

    browser->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    jassert (plugin.width > 0 && plugin.height > 0);
    setSize (plugin.width, plugin.height);

    // After the size: setting the limits on an editor with none would report the smallest
    if (plugin.resizeLimits.has_value())
    {
        setResizable (true, true);
        setResizeLimits (plugin.resizeLimits->minWidth, plugin.resizeLimits->minHeight,
                         plugin.resizeLimits->maxWidth, plugin.resizeLimits->maxHeight);
    }

    jassert (plugin.tickHz >= updateHz && plugin.tickHz % updateHz == 0);
    startTimerHz (ticksPerUpdate * updateHz);
}

WebViewEditor::~WebViewEditor()
{
    if (overlay != nullptr)
        overlay->removeComponentListener (this);
}

void WebViewEditor::componentVisibilityChanged (juce::Component&)
{
    const auto pageShows = ! overlay->isVisible();
    browser->setVisible (pageShows);

    // JUCE sends a hidden page nothing, so it starts again with what is true now
    if (pageShows)
        browser->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());
}

juce::WebBrowserComponent::Options WebViewEditor::createOptions()
{
    auto options = juce::WebBrowserComponent::Options{}
                       .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
                       .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2{}
                                                    .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory))
                                                    .withBackgroundColour (plugin.background))
                       .withNativeIntegrationEnabled()
                       // JUCE would send a hidden page to a blank one, which pageAboutToLoad refuses, and then
                       // wait for it without end once the page shows again
                       .withKeepPageLoadedWhenBrowserIsHidden()
                       .withResourceProvider ([this] (const auto& url) { return getResource (url); });

    for (auto& relay : relays)
        options = options.withOptionsFrom (*relay);

    options = withPresetFunctions (options);

   #if JUCE_MODULE_AVAILABLE_activation
    options = withActivationFunctions (options);
   #endif

   #if JUCE_MODULE_AVAILABLE_updates
    options = withUpdateFunctions (options);
   #endif

    // Completes with a message for the user, empty once saved
    options = options.withNativeFunction ("screenshot", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion complete)
    {
        WebViewScreenshot::of (*browser, [editor = juce::Component::SafePointer<WebViewEditor> (this), pluginName = processor.getName(),
                                          completeSave = std::move (complete)] (const juce::Image& image)
        {
            const auto result = Screenshot::saveToDesktop (image, pluginName);

            // The completion needs the browser, which goes with the editor
            if (editor != nullptr)
                completeSave (result.getErrorMessage());
        });
    });

    options = options.withNativeFunction ("pageVisible", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion complete)
    {
        pageVisible = args[0];
        complete ({});
    });

    if (plugin.withOptions != nullptr)
        options = plugin.withOptions (std::move (options));

    return options
        .withInitialisationData ("uiInfo", juce::String (uiInfoJson (plugin.specs, JucePlugin_VersionString, buildCommit)))
        .withInitialisationData ("activationStatus", juce::JSON::toString (activationStatus(), true))
        .withInitialisationData ("running", About::running (processor));
}

juce::WebBrowserComponent::Options WebViewEditor::withPresetFunctions (const juce::WebBrowserComponent::Options& options)
{
    using Args = juce::Array<juce::var>;
    using Completion = juce::WebBrowserComponent::NativeFunctionCompletion;

    if (plugin.presets == nullptr)
        return options;

    auto& presets = *plugin.presets;

    const auto userPresetCall = [&presets] (auto action)
    {
        return [&presets, action] (const Args& args, Completion complete)
        {
            const auto preset = findPreset (presets, args[0]);
            complete (preset.has_value() ? action (*preset, args).getErrorMessage() : juce::String ("That preset no longer exists."));
        };
    };

    return options
        .withInitialisationData ("presetStatus", juce::JSON::toString (presetStatus (presets), true))
        .withNativeFunction ("presetStatus", [&presets] (const Args&, Completion complete)
        {
            complete (presetStatus (presets));
        })
        .withNativeFunction ("presetList", [&presets] (const Args&, Completion complete)
        {
            presets.refreshUserPresets();

            juce::Array<juce::var> list;

            for (const auto& preset : presets.getPresets())
                list.add (toVar (preset.name, preset.category, preset.isFactory));

            complete (list);
        })
        .withNativeFunction ("presetCurrent", [&presets] (const Args&, Completion complete)
        {
            const auto preset = presets.getCurrentPreset();
            complete (preset.has_value() ? toVar (preset->name, preset->category, preset->isFactory) : juce::var());
        })
        .withNativeFunction ("presetLoad", [&presets] (const Args& args, Completion complete)
        {
            const auto preset = findPreset (presets, args[0]);
            complete (preset.has_value() && presets.loadPreset (*preset));
        })
        .withNativeFunction ("presetInit", [&presets] (const Args&, Completion complete)
        {
            presets.loadInit();
            complete ({});
        })
        .withNativeFunction ("presetStep", [&presets] (const Args& args, Completion complete)
        {
            if (static_cast<int> (args[0]) > 0)
                presets.loadNext();
            else
                presets.loadPrevious();

            complete ({});
        })
        .withNativeFunction ("presetExists", [&presets] (const Args& args, Completion complete)
        {
            complete (presets.userPresetExists (args[0].toString()));
        })
        .withNativeFunction ("presetSave", [&presets] (const Args& args, Completion complete)
        {
            complete (presets.saveUserPreset (args[0].toString(), args[1].toString()).getErrorMessage());
        })
        .withNativeFunction ("presetRename", userPresetCall ([&presets] (const PresetManager::Preset& preset, const Args& args)
        {
            return presets.renameUserPreset (preset, args[1].toString());
        }))
        .withNativeFunction ("presetDelete", userPresetCall ([&presets] (const PresetManager::Preset& preset, const Args&)
        {
            return presets.deleteUserPreset (preset);
        }))
        .withNativeFunction ("presetShowFolder", [&presets] (const Args&, Completion complete)
        {
            presets.showUserDirectory();
            complete ({});
        });
}

// The page reads this in every plugin: never shown in one without the activation module
juce::var WebViewEditor::activationStatus() const
{
    auto show = false;
    juce::String machine;

   #if JUCE_MODULE_AVAILABLE_activation
    if (activation != nullptr)
    {
        show = activation->needsActivation();
        machine = activation->machineCode();
    }
   #endif

    auto status = std::make_unique<juce::DynamicObject>();
    status->setProperty ("show", show);
    status->setProperty ("machine", machine);

    return juce::var (status.release());
}

#if JUCE_MODULE_AVAILABLE_activation
juce::WebBrowserComponent::Options WebViewEditor::withActivationFunctions (const juce::WebBrowserComponent::Options& options)
{
    using Args = juce::Array<juce::var>;
    using Completion = juce::WebBrowserComponent::NativeFunctionCompletion;

    if (activation == nullptr)
        return options;

    // Paste and import complete with a message for the user, empty when there is nothing to say
    return options
        .withNativeFunction ("activationStatus", [this] (const Args&, Completion complete)
        {
            complete (activationStatus());
        })
        .withNativeFunction ("activationOpenBrowser", [this] (const Args&, Completion complete)
        {
            activation->openBrowser();
            complete ({});
        })
        .withNativeFunction ("activationPaste", [this] (const Args&, Completion complete)
        {
            complete (activation->paste());
        })
        .withNativeFunction ("activationImport", [this] (const Args&, Completion complete)
        {
            activation->importFile ([completeImport = std::move (complete)] (const juce::String& message) { completeImport (message); });
        });
}

// Once a second, in case another instance activated this plugin
void WebViewEditor::checkActivation()
{
    if (! activationBarShowing || ++ticksSinceActivationCheck < updateHz)
        return;

    ticksSinceActivationCheck = 0;
    activation->refresh();

    if (! activation->needsActivation())
    {
        activationBarShowing = false;
        browser->emitEventIfBrowserIsVisible ("activationStatus", activationStatus());
    }
}
#endif

#if JUCE_MODULE_AVAILABLE_updates
// As UpdateStage in web/backend.ts. Nothing until the user opens the update
static juce::String updateStageName (updates::UpdateDownload::Stage stage)
{
    using Stage = updates::UpdateDownload::Stage;

    switch (stage)
    {
        case Stage::asking:       return "asking";
        case Stage::ready:        return "ready";
        case Stage::downloading:  return "downloading";
        case Stage::saved:        return "saved";
        case Stage::failed:       return "failed";
        case Stage::idle:         break;
    }

    return {};
}

juce::var WebViewEditor::updateStatus() const
{
    auto status = std::make_unique<juce::DynamicObject>();
    status->setProperty ("notice", updateActions->notice());
    status->setProperty ("checking", updateActions->isChecking());

    const auto shown = updateActions->release();

    if (const auto stage = updateStageName (shown.stage); stage.isNotEmpty())
    {
        auto release = std::make_unique<juce::DynamicObject>();
        release->setProperty ("stage", stage);
        release->setProperty ("version", shown.release.version);
        release->setProperty ("notes", shown.release.notes);
        release->setProperty ("hasInstaller", shown.release.hasInstaller);
        release->setProperty ("progress", shown.progress);
        release->setProperty ("fileName", shown.file.getFileName());
        release->setProperty ("site", updateActions->site());
       #if JUCE_MAC
        release->setProperty ("fileManager", "Finder");
       #else
        release->setProperty ("fileManager", "Explorer");
       #endif
        status->setProperty ("release", juce::var (release.release()));
    }

    return juce::var (status.release());
}

// The page has these, and updateStatus to start with, only in a plugin that checks
juce::WebBrowserComponent::Options WebViewEditor::withUpdateFunctions (const juce::WebBrowserComponent::Options& options)
{
    using Args = juce::Array<juce::var>;
    using Completion = juce::WebBrowserComponent::NativeFunctionCompletion;

    if (updateActions == nullptr)
        return options;

    return options
        .withInitialisationData ("updateStatus", juce::JSON::toString (updateStatus(), true))
        .withNativeFunction ("updateStatus", [this] (const Args&, Completion complete)
        {
            complete (updateStatus());
        })
        .withNativeFunction ("updateOpenPage", [this] (const Args&, Completion complete)
        {
            updateActions->openPage();
            complete ({});
        })
        .withNativeFunction ("updateSetChecking", [this] (const Args& args, Completion complete)
        {
            updateActions->setChecking (args[0]);
            complete ({});
        })
        .withNativeFunction ("updateShowRelease", [this] (const Args&, Completion complete)
        {
            updateActions->showRelease();
            complete (updateStatus());
        })
        .withNativeFunction ("updateDownload", [this] (const Args&, Completion complete)
        {
            updateActions->download();
            complete ({});
        })
        .withNativeFunction ("updateCancelDownload", [this] (const Args&, Completion complete)
        {
            updateActions->cancelDownload();
            complete ({});
        })
        .withNativeFunction ("updateShowDownloaded", [this] (const Args&, Completion complete)
        {
            updateActions->showDownloaded();
            complete ({});
        });
}
#endif

std::optional<juce::WebBrowserComponent::Resource> WebViewEditor::getResource (const juce::String& url)
{
    const auto path = url == "/" ? juce::String ("index.html") : url.fromFirstOccurrenceOf ("/", false, false);

    if (auto* entry = uiZip.getEntry (path))
    {
        const std::unique_ptr<juce::InputStream> stream (uiZip.createStreamForEntry (*entry));

        if (stream != nullptr)
            return juce::WebBrowserComponent::Resource { readAll (*stream), mimeTypeFor (path) };
    }

    return std::nullopt;
}

bool WebViewEditor::pageShowing() const
{
    return pageVisible && browser->isShowing();
}

// A page that can't be seen is sent nothing: each event costs more there than on screen
void WebViewEditor::timerCallback()
{
    if (! pageShowing())
    {
        pageWasShowing = false;
        return;
    }

    // Back in view: what was played meanwhile is dropped, and the page hears where the level stands
    if (! std::exchange (pageWasShowing, true))
    {
        if (plugin.meter != nullptr)
            plugin.meter->reset();

        lastLevelSilent = false;
    }

    if (plugin.onTick != nullptr)
        plugin.onTick ([this] (const juce::Identifier& name, const juce::var& payload)
        {
            browser->emitEventIfBrowserIsVisible (name, payload);
        });

    // The rest runs updateHz times a second
    if (++ticksSinceUpdate < ticksPerUpdate)
        return;

    ticksSinceUpdate = 0;

    if (plugin.meter != nullptr)
    {
        juce::Array<juce::var> peaks;
        bool silent = true;

        for (int channel = 0; channel < plugin.meter->getNumChannels(); ++channel)
        {
            const auto peak = plugin.meter->readAndReset (channel);
            silent = silent && peak == 0.0f;
            peaks.add (peak);
        }

        // As the demo's processor.js: silence is sent once, then nothing until there's sound
        if (! silent || ! lastLevelSilent)
        {
            auto level = std::make_unique<juce::DynamicObject>();
            level->setProperty ("peaks", peaks);
            browser->emitEventIfBrowserIsVisible ("level", juce::var (level.release()));
        }

        lastLevelSilent = silent;
    }

    if (plugin.presets != nullptr)
    {
        if (const auto change = plugin.presets->getChangeCounter(); change != lastPresetChange)
        {
            lastPresetChange = change;
            browser->emitEventIfBrowserIsVisible ("presetStatus", presetStatus (*plugin.presets));
        }
    }

   #if JUCE_MODULE_AVAILABLE_updates
    if (updateStatusUnsent)
    {
        updateStatusUnsent = false;
        browser->emitEventIfBrowserIsVisible ("updateStatus", updateStatus());
    }
   #endif

   #if JUCE_MODULE_AVAILABLE_activation
    checkActivation();
   #endif
}

void WebViewEditor::paint (juce::Graphics& g)
{
    g.fillAll (plugin.background);
}

void WebViewEditor::resized()
{
    browser->setBounds (getLocalBounds());

    if (overlay != nullptr)
        overlay->setBounds (getLocalBounds());

    if (plugin.onResized != nullptr)
        plugin.onResized (getWidth(), getHeight());
}
