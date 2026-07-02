#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/TTSControlsComponent.h"
#include "UI/VoiceGridComponent.h"
#include "Version.h"
#include "BinaryData.h"

//==============================================================================
// PluginEditor — 600x780 vertical layout
//
// Background layers (bottom to top):
//   1. v3 gridpaper PNG tiled across full window
//   2. v6 under_cloud@2x PNG, top section
//   3. v6 lilbubbles@2x PNG, floated above selected voice column
//   4. v6 params_bg@2x PNG, full-window overlay
//==============================================================================
class TTSS2AudioProcessorEditor : public juce::AudioProcessorEditor,
                                  private juce::Timer
{
public:
    explicit TTSS2AudioProcessorEditor (TTSS2AudioProcessor&);
    ~TTSS2AudioProcessorEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    TTSS2AudioProcessor& processorRef;

    TTSControlsComponent ttsControls;
    VoiceGridComponent voiceGrid;

    juce::Label versionLabel;

    juce::Image bgGridpaper;
    juce::Image underCloud;
    juce::Image bubblesOverlay;
    juce::Image paramsOverlay;
    juce::Image voicesBackground;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TTSS2AudioProcessorEditor)
};
