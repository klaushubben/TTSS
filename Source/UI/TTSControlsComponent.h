#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "EmojiLookAndFeel.h"
#include "BinaryData.h"

//==============================================================================
// v2 TTSControlsComponent — positioned inside the speech bubble area
//   - Text input with dotted underline, large font, centered
//   - Voice selector: "MY NAME IS:" + pill-shaped dropdown
//   - Rate slider: emoji handle (🐌🐢🦎🦋🐝), solid black track
//   - Trim slider: emoji handle (✂️), dashed left / solid right track
//   - Volume slider: emoji handle (🔇🔈🔉🔊), solid black track
//   - No pitch slider, no text readouts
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

    juce::TextEditor textEditor;
    juce::ComboBox voiceCombo;
    juce::Label voiceLabel;
    std::unique_ptr<juce::Drawable> voiceBackground;

    juce::Slider rateSlider, volumeSlider, trimThresholdSlider;

    EmojiSliderLookAndFeel rateLnf, volumeLnf, trimLnf;

    // Playback mode — centered read-only text showing the current playing phrase
    juce::Label playbackLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        rateAttach, volumeAttach, trimThresholdAttach;

    bool voicesPopulated = false;
    int lastSelectedStep = -1;

    std::unique_ptr<juce::Drawable> volSpeakerIcons[4]; // speakers 01-04
    std::unique_ptr<juce::Drawable> volSpeakerMute;

    juce::Rectangle<int> voiceRowBounds; // cached for paint()

    void updateSliderEmoji();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TTSControlsComponent)
};
