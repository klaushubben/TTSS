#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/TTSControlsComponent.h"
#include "UI/StepGridComponent.h"
#include "UI/TimeSectionComponent.h"
#include "Version.h"
#include "BinaryData.h"

//==============================================================================
// v2 PluginEditor — 600x800 vertical layout
//
// Layout (top to bottom):
//   - Background: cloud bubble (edit mode) or oval bubble + step tail (playback mode)
//   - TTSControlsComponent: text input, voice selector, sliders (inside bubble area)
//   - StepGridComponent: face row, numSteps row, mutes row
//   - TimeSectionComponent: timer, brace, fraction, arrows, triplet
//
// Thought bubbles (3 circles) drawn between cloud and face row when a step is selected.
// Step tail drawn from oval bubble to nowStep face when no step is selected.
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
    StepGridComponent stepGrid;
    TimeSectionComponent timeSection;

    juce::Label versionLabel;

    // SVG drawables — dual-mode background
    std::unique_ptr<juce::Drawable> cloudBubble;   // Edit/thought mode
    std::unique_ptr<juce::Drawable> ovalBubble;    // Playback/speech mode

    // Step tail SVG path data (viewBox 0 0 60 80, 1-indexed)
    static const char* stepTailPathData[8];
    std::unique_ptr<juce::Drawable> cachedStepTails[8];

    std::unique_ptr<juce::Drawable> lilBubbles;

    void drawThoughtBubbles (juce::Graphics& g, float targetX);
    void drawStepTail (juce::Graphics& g, int stepIndex);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TTSS2AudioProcessorEditor)
};
