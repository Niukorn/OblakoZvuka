#include "PluginEditor.h"
#include "BinaryData.h"

OblakoZvukaAudioProcessorEditor::OblakoZvukaAudioProcessorEditor (OblakoZvukaAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    auto options = juce::WebBrowserComponent::Options{}
        .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
        .withWinWebView2Options (
            juce::WebBrowserComponent::Options::WinWebView2{}
                .withUserDataFolder (juce::File::getSpecialLocation (juce::File::tempDirectory))
        )
        .withNativeIntegrationEnabled()
        .withEventListener ("paramsChanged", [this] (const juce::var& data) {
            handleParamsFromUI (data);
        })
        .withResourceProvider ([] (const juce::String& url) -> std::optional<juce::WebBrowserComponent::Resource> {
            if (url == "/" || url == "/index.html")
            {
                std::vector<std::byte> bytes (BinaryData::index_htmlSize);
                std::memcpy (bytes.data(), BinaryData::index_html, BinaryData::index_htmlSize);
                return juce::WebBrowserComponent::Resource { std::move (bytes), "text/html; charset=utf-8" };
            }
            return std::nullopt;
        });

    webView = std::make_unique<juce::WebBrowserComponent> (options);
    addAndMakeVisible (*webView);
    webView->goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    setSize (960, 580);
}

OblakoZvukaAudioProcessorEditor::~OblakoZvukaAudioProcessorEditor() = default;

void OblakoZvukaAudioProcessorEditor::handleParamsFromUI (const juce::var& data)
{
    if (auto* obj = data.getDynamicObject())
    {
        const auto& props = obj->getProperties();
        for (int i = 0; i < props.size(); ++i)
        {
            const auto name = props.getName (i).toString();
            const float val = static_cast<float> (props.getValueAt (i));
            if (auto* param = audioProcessor.apvts.getParameter (name))
                param->setValueNotifyingHost (param->convertTo0to1 (val));
        }
    }
}

void OblakoZvukaAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0e0c0a));
}

void OblakoZvukaAudioProcessorEditor::resized()
{
    if (webView)
        webView->setBounds (getLocalBounds());
}
