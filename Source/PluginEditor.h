#pragma once

#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>

class OblakoZvukaAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit OblakoZvukaAudioProcessorEditor (OblakoZvukaAudioProcessor&);
    ~OblakoZvukaAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    OblakoZvukaAudioProcessor& audioProcessor;
    std::unique_ptr<juce::WebBrowserComponent> webView;

    void handleParamsFromUI (const juce::var& data);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OblakoZvukaAudioProcessorEditor)
};
