#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include "../Parameters.h"
#include "BinaryData.h"
#include "EmojiLookAndFeel.h"

class TTSS2AudioProcessor;

//==============================================================================
// EightVoice VoiceGridComponent — four horizontal rows:
//   Row 1: Voice emoji buttons (track select) — 8 columns, always visible
//   Row 2: Mute buttons (🔈/🔊/🔇) — 8 columns, always visible
//   Row 3: MIDI note display — 8 columns, note name + incr/decr
//   Row 4: Retrigger toggle — 8 columns
//
// Voice emoji state (priority order):
//   1. rendering → 💾
//   2. muted → 🤐 (80% scale), except selected+not-noteOn → 🤔 (normal)
//   3. actively playing → 😀
//   4. selected → 🤔
//   5. default → 🙂
//
// Selection is nullable — clicking the selected face deselects (returns -1).
//==============================================================================
class VoiceGridComponent : public juce::Component,
                           public juce::Timer
{
public:
    VoiceGridComponent (TTSS2AudioProcessor& processor);
    ~VoiceGridComponent() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void timerCallback() override;

    // Returns the horizontal centre X of a voice column (for thought bubble positioning)
    float getStepCentreX (int stepIndex) const;

    // Row layout constants
    static constexpr int faceRowHeight      = 92;
    static constexpr int faceRowOffset      = 20;
    static constexpr int muteRowHeight      = 42;
    static constexpr int muteGap            = 8;
    static constexpr int muteRowBaseY       = faceRowHeight + muteGap;
    static constexpr int volRowHeight       = 100;
    static constexpr int volGap             = 4;
    static constexpr int noteGap            = 2;
    static constexpr int upBtnH             = 16;
    static constexpr int noteLabelH         = 20;
    static constexpr int downBtnH           = 16;
    static constexpr int noteSubGap         = -1;
    static constexpr int noteRowHeight      = upBtnH + noteSubGap + noteLabelH + noteSubGap + downBtnH;
    static constexpr int retriggerRowHeight = 30;
    static constexpr int retriggerGap       = 10;

    int getTotalHeight() const
    {
        return faceRowHeight + muteGap + muteRowHeight
             + volGap + volRowHeight
             + noteGap + noteRowHeight
             + retriggerGap + retriggerRowHeight;
    }
    int getFaceRowY() const { return faceRowOffset; }
    int getMuteRowY() const { return muteRowBaseY; }

    static juce::String midiNoteToName (int noteNumber);

private:
    static constexpr float voicesBgWidth = 574.3487f;
    static constexpr float firstVoiceCentreInBg = 55.0f;
    static constexpr float voicePitchInBg = 67.0f;
    static constexpr float rightmostVoiceNudge = 4.0f;
    static constexpr float volumeHandleWidthRatio = 0.4f;
 
    float getVoicesBgOffsetX() const;
    float getVoicePitch() const;
    int getVoiceColumnAtX (float x) const;

    TTSS2AudioProcessor& proc;
    int lastSelectedStep = -1;
    uint32_t lastActiveVoiceMask = 0;
    uint8_t lastGroupMask = 0;

    juce::Image unmutedIcon;
    juce::Image mutedIcon;
    juce::Image upBtnImg;
    juce::Image downBtnImg;
    juce::Image layerOptionImg;
    juce::Image retrigOptionImg;

    VoiceVolumeSliderLnf voiceVolLnf;
    juce::Slider voiceVolSliders[maxSteps];
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> voiceVolAttach[maxSteps];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceGridComponent)
};
