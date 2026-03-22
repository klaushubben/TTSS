#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters.h"

class TTSS2AudioProcessor;

//==============================================================================
// Time section: ⏱️ { 1/N ▲▼ 🥉
// Centered horizontally, 20px gaps between elements.
// Fraction drawn as two text elements with a rotated rectangle slash.
// ▲▼ buttons cycle the denominator (1,2,4,8,16).
// 🥉 toggles triplet mode (white overlay when disabled).
//==============================================================================
class TimeSectionComponent : public juce::Component
{
public:
    TimeSectionComponent (TTSS2AudioProcessor& processor);

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    TTSS2AudioProcessor& proc;

    // Division denominator values matching the stepDivision parameter choices:
    // 0="1/1", 1="1/2", 2="1/2t", 3="1/4", 4="1/4t", 5="1/8", 6="1/8t", 7="1/16"
    // Non-triplet denominators: 1, 2, 4, 8, 16
    static constexpr int denomValues[] = { 1, 2, 4, 8, 16 };
    static constexpr int numDenoms = 5;

    int getDenomFromDivision (int divisionIndex) const;
    bool isTripletFromDivision (int divisionIndex) const;
    int divisionIndexFromDenomAndTriplet (int denom, bool triplet) const;

    // Hit regions (set in resized/paint, tested in mouseDown)
    juce::Rectangle<int> upBtnBounds, downBtnBounds, tripletBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimeSectionComponent)
};
