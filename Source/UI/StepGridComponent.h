#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Parameters.h"
#include "BinaryData.h"

class TTSS2AudioProcessor;

//==============================================================================
// v2 StepGridComponent — three horizontal rows:
//   Row 1: Face emoji buttons (track select) — 8 columns
//   Row 2: NumSteps buttons (➡️/↩/✕) — 8 columns
//   Row 3: Mute buttons (🔈/🔊/🔇) — 8 columns, hidden for inactive steps
//
// Face emoji state (priority order):
//   1. inactive (>= numSteps) → 😴
//   2. rendering → 💾 (TODO: needs per-step synthesis state)
//   3. muted → 🤐 (except selected+not-playing → 🤔)
//   4. playing (== nowStep) → 😀
//   5. selected → 🤔
//   6. default → 🙂
//
// Selection is nullable — clicking the selected face deselects (returns -1).
//==============================================================================
class StepGridComponent : public juce::Component,
                           public juce::Timer
{
public:
    StepGridComponent (TTSS2AudioProcessor& processor);
    ~StepGridComponent() override;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void timerCallback() override;

    // Returns the horizontal centre X of a step column (for thought bubble / tail positioning)
    float getStepCentreX (int stepIndex) const;

    // Row layout constants
    static constexpr int faceRowHeight = 92;
    static constexpr int numStepsRowHeight = 34;
    static constexpr int muteRowHeight = 42;
    static constexpr int faceToNsGap = -8; // numSteps row position
    static constexpr int muteGap = 2;
    static constexpr int timingRowHeight = 40;
    static constexpr int timingGap = 2;

    int getTotalHeight() const { return faceRowHeight + faceToNsGap + numStepsRowHeight + muteGap + muteRowHeight + timingGap + timingRowHeight; }
    int getFaceRowY() const { return 0; }

private:
    TTSS2AudioProcessor& proc;
    int lastCurrentStep = -1;
    int lastSelectedStep = -1;
    int lastNumSteps = -1;

    std::unique_ptr<juce::Drawable> nextIcon;
    std::unique_ptr<juce::Drawable> nextGreyIcon;
    std::unique_ptr<juce::Drawable> loopIcon;
    std::unique_ptr<juce::Drawable> speakerIcons[4]; // 01-04 (volume levels)
    std::unique_ptr<juce::Drawable> speakerMuteIcon;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StepGridComponent)
};
