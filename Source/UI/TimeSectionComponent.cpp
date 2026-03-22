#include "TimeSectionComponent.h"
#include "../PluginProcessor.h"

TimeSectionComponent::TimeSectionComponent (TTSS2AudioProcessor& processor)
    : proc (processor)
{
}

int TimeSectionComponent::getDenomFromDivision (int divisionIndex) const
{
    // stepDivision choices: "1/1","1/2","1/2t","1/4","1/4t","1/8","1/8t","1/16"
    switch (divisionIndex)
    {
        case 0: return 1;   // 1/1
        case 1: return 2;   // 1/2
        case 2: return 2;   // 1/2t
        case 3: return 4;   // 1/4
        case 4: return 4;   // 1/4t
        case 5: return 8;   // 1/8
        case 6: return 8;   // 1/8t
        case 7: return 16;  // 1/16
        default: return 4;
    }
}

bool TimeSectionComponent::isTripletFromDivision (int divisionIndex) const
{
    return divisionIndex == 2 || divisionIndex == 4 || divisionIndex == 6;
}

int TimeSectionComponent::divisionIndexFromDenomAndTriplet (int denom, bool triplet) const
{
    if (denom == 1) return 0;
    if (denom == 2) return triplet ? 2 : 1;
    if (denom == 4) return triplet ? 4 : 3;
    if (denom == 8) return triplet ? 6 : 5;
    if (denom == 16) return 7; // no triplet variant for 1/16
    return 5; // default 1/8
}

void TimeSectionComponent::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    int currentDivision = (int) proc.apvts.getRawParameterValue (ParamIDs::stepDivision)->load();
    int denom = getDenomFromDivision (currentDivision);
    bool isTriplet = isTripletFromDivision (currentDivision);

    // Layout: ⏱️ { 1/N ▲▼ 🥉 — centered with 20px gaps
    // We'll calculate positions from the center

    const float gap = 20.0f;
    const float timerW = 84.0f;
    const float braceW = 40.0f;
    const float fractionW = 50.0f;
    const float arrowsW = 33.0f;
    const float tripletW = 63.0f;

    float totalW = timerW + gap + braceW + gap + fractionW + gap + arrowsW + gap + tripletW;
    float startX = ((float) area.getWidth() - totalW) * 0.5f;
    float centreY = (float) area.getHeight() * 0.5f;

    // ⏱️ Timer label
    g.setFont (juce::FontOptions (84.0f));
    auto timerBounds = juce::Rectangle<float> (startX, 0.0f, timerW, (float) area.getHeight());
    g.drawText (juce::String::fromUTF8 ("\xe2\x8f\xb1\xef\xb8\x8f"), timerBounds,
                juce::Justification::centred, false);

    // { Brace
    float braceX = startX + timerW + gap;
    g.setFont (juce::FontOptions ("Arial Narrow", 102.0f, juce::Font::plain));
    g.setColour (juce::Colours::black);
    auto braceBounds = juce::Rectangle<float> (braceX, -8.0f, braceW, (float) area.getHeight());
    g.drawText ("{", braceBounds, juce::Justification::centred, false);

    // 1/N Fraction
    float fracX = braceX + braceW + gap;
    auto fracBounds = juce::Rectangle<float> (fracX, 0.0f, fractionW, (float) area.getHeight());

    // Numerator "1" — offset left 12px
    g.setFont (juce::FontOptions ("Arial Narrow", 42.0f, juce::Font::bold));
    g.setColour (juce::Colours::black);
    auto numBounds = juce::Rectangle<float> (fracX - 12.0f, centreY - 40.0f, fractionW, 30.0f);
    g.drawText ("1", numBounds, juce::Justification::centred, false);

    // Denominator — offset right 12px
    auto denomBounds = juce::Rectangle<float> (fracX + 12.0f, centreY + 10.0f, fractionW, 30.0f);
    g.drawText (juce::String (denom), denomBounds, juce::Justification::centred, false);

    // Slash — rotated rectangle
    {
        juce::Graphics::ScopedSaveState save (g);
        float slashCX = fracX + fractionW * 0.5f;
        float slashCY = centreY;
        g.addTransform (juce::AffineTransform::rotation (-1.05f, slashCX, slashCY)); // ~-60 degrees
        g.setColour (juce::Colour (0xFF231f20));
        g.fillRect (slashCX - 25.0f, slashCY - 2.5f, 50.0f, 5.0f);
    }

    // ▲▼ Arrow buttons
    float arrowX = fracX + fractionW + gap;
    float btnH = 33.0f;
    float btnGap = 8.0f;
    float arrowsTop = centreY - btnH - btnGap * 0.5f;

    // Find current denom index for enabled/disabled state
    int denomIdx = -1;
    for (int i = 0; i < numDenoms; ++i)
        if (denomValues[i] == denom) { denomIdx = i; break; }

    bool upEnabled = (denomIdx > 0);
    bool downEnabled = (denomIdx < numDenoms - 1);

    // Up button
    upBtnBounds = juce::Rectangle<int> ((int) arrowX, (int) arrowsTop,
                                         (int) arrowsW, (int) btnH);
    g.setColour (upEnabled ? juce::Colours::black : juce::Colour (0xFFCCCCCC));
    g.fillRoundedRectangle (upBtnBounds.toFloat(), 5.0f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (18.0f));
    g.drawText (juce::String::fromUTF8 ("\xe2\x96\xb2"), upBtnBounds.toFloat(),
                juce::Justification::centred, false);

    // Down button
    downBtnBounds = juce::Rectangle<int> ((int) arrowX, (int) (arrowsTop + btnH + btnGap),
                                           (int) arrowsW, (int) btnH);
    g.setColour (downEnabled ? juce::Colours::black : juce::Colour (0xFFCCCCCC));
    g.fillRoundedRectangle (downBtnBounds.toFloat(), 5.0f);
    g.setColour (juce::Colours::white);
    g.drawText (juce::String::fromUTF8 ("\xe2\x96\xbc"), downBtnBounds.toFloat(),
                juce::Justification::centred, false);

    // 🥉 Triplet toggle
    float tripX = arrowX + arrowsW + gap;
    tripletBounds = juce::Rectangle<int> ((int) tripX, (int) (centreY - tripletW * 0.5f),
                                           (int) tripletW, (int) tripletW);

    g.setFont (juce::FontOptions (63.0f));
    g.drawText (juce::String::fromUTF8 ("\xF0\x9F\xA5\x89"), tripletBounds.toFloat(),
                juce::Justification::centred, false);

    // White overlay when triplet is disabled
    if (! isTriplet)
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.fillRoundedRectangle (tripletBounds.toFloat().reduced (4.0f), 4.0f);
    }
}

void TimeSectionComponent::resized()
{
    repaint();
}

void TimeSectionComponent::mouseDown (const juce::MouseEvent& e)
{
    auto pos = e.getPosition();
    int currentDivision = (int) proc.apvts.getRawParameterValue (ParamIDs::stepDivision)->load();
    int denom = getDenomFromDivision (currentDivision);
    bool isTriplet = isTripletFromDivision (currentDivision);

    int denomIdx = -1;
    for (int i = 0; i < numDenoms; ++i)
        if (denomValues[i] == denom) { denomIdx = i; break; }

    if (upBtnBounds.contains (pos) && denomIdx > 0)
    {
        int newDenom = denomValues[denomIdx - 1];
        // 1/16 has no triplet variant, so clear triplet if going to 1/1
        bool newTriplet = (newDenom == 1 || newDenom == 16) ? false : isTriplet;
        int newIdx = divisionIndexFromDenomAndTriplet (newDenom, newTriplet);
        auto* param = proc.apvts.getParameter (ParamIDs::stepDivision);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) newIdx));
        param->endChangeGesture();
        repaint();
    }
    else if (downBtnBounds.contains (pos) && denomIdx < numDenoms - 1)
    {
        int newDenom = denomValues[denomIdx + 1];
        bool newTriplet = (newDenom == 16) ? false : isTriplet;
        int newIdx = divisionIndexFromDenomAndTriplet (newDenom, newTriplet);
        auto* param = proc.apvts.getParameter (ParamIDs::stepDivision);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) newIdx));
        param->endChangeGesture();
        repaint();
    }
    else if (tripletBounds.contains (pos))
    {
        // Toggle triplet — only available for 1/2, 1/4, 1/8
        if (denom != 1 && denom != 16)
        {
            int newIdx = divisionIndexFromDenomAndTriplet (denom, ! isTriplet);
            auto* param = proc.apvts.getParameter (ParamIDs::stepDivision);
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) newIdx));
            param->endChangeGesture();
            repaint();
        }
    }
}
