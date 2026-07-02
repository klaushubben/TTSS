#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include "../PluginProcessor.h"
#include "EmojiLookAndFeel.h"
#include "BinaryData.h"

//==============================================================================
// TTSControlsComponent — speech bubble control panel for the selected voice
//   - Voice selector + generate button
//   - Phrase text input with dotted underline
//   - Rate / pitch / trim sliders with readouts
//   - Playback label shown when no voice is selected
//==============================================================================
class TTSControlsComponent : public juce::Component,
                              public juce::Timer
{
public:
    TTSControlsComponent (TTSS2AudioProcessor& processor);
    ~TTSControlsComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void timerCallback() override;

private:
    TTSS2AudioProcessor& proc;

    juce::Label voiceLabel;
    juce::TextEditor textEditor;
    juce::Label saysLabel;
    juce::ComboBox voiceCombo;
    juce::ImageButton generateButton;

    juce::Slider rateSlider, pitchSlider, trimMsSlider;
    juce::Label rateReadout, pitchReadout, trimReadout;

    EmojiSliderLookAndFeel rateLnf, pitchLnf, trimLnf;

    // Playback mode — centered read-only text showing the current playing phrase
    juce::Label playbackLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        rateAttach, pitchAttach, trimMsAttach;

    bool voicesPopulated = false;
    int lastSelectedStep = -1;
    uint8_t lastGroupMask = 0;

    void updateSliderEmoji();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TTSControlsComponent)
};
