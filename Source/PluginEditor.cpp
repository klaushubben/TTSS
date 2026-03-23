#include "PluginEditor.h"

// Step tail SVG path data from UI v2 state2.svg (viewBox 0 0 60 80)
// These triangular shapes point from the speech bubble down to each step face.
const char* TTSS2AudioProcessorEditor::stepTailPathData[8] = {
    // step1
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M11.8213,39.8017l-1.1721,8.1597c-.0256.1782.1602.2304.2621.0736l4.6645-7.1756' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>",
    // step2
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M15.4095,41.0234l.3756,6.9603c.0082.152.1998.1841.2703.0453l3.2265-6.3539' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>",
    // step3
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M20.6623,41.9544l.9017,6.0063c.0197.1312.2127.1528.2723.0305l2.7278-5.5968' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>",
    // step4
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M25.6447,42.0885l1.6757,5.6475c.0366.1233.2313.1288.2746.0076l1.9845-5.5434' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>",
    // step5
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M30.5048,42.3332l2.1721,5.9949c.0474.1309.2419.12.2743-.0155l1.484-6.1984' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>",
    // step6
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M35.2917,42.0987l2.9422,6.3769c.0643.1393.2569.1181.2718-.0298l.6811-6.7718' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>",
    // step7
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M39.4003,41.9331l3.5478,6.188c.0775.1351.2674.0963.2679-.0548l.0237-6.9153' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>",
    // step8
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 60 80'>"
    "<path d='M43.4008,40.7605l4.7603,7.5226c.104.1643.2895.1081.2618-.0793l-1.27-8.5766' fill='#fff' stroke='#000' stroke-miterlimit='10' stroke-width='.5'/>"
    "</svg>"
};

TTSS2AudioProcessorEditor::TTSS2AudioProcessorEditor (TTSS2AudioProcessor& p)
    : AudioProcessorEditor (p),
      processorRef (p),
      ttsControls (p),
      stepGrid (p),
      timeSection (p)
{
    setSize (600, 800);

    // Load SVG assets
    cloudBubble = juce::Drawable::createFromImageData (
        BinaryData::bubblebackground_v2_svg, BinaryData::bubblebackground_v2_svgSize);
    ovalBubble = juce::Drawable::createFromImageData (
        BinaryData::oval_bubble_svg, BinaryData::oval_bubble_svgSize);

    lilBubbles = juce::Drawable::createFromImageData (
        BinaryData::lilbubbles_svg, BinaryData::lilbubbles_svgSize);

    // Pre-parse step tail SVGs
    for (int i = 0; i < 8; ++i)
    {
        auto xml = juce::XmlDocument::parse (juce::String (stepTailPathData[i]));
        if (xml != nullptr)
            cachedStepTails[i] = juce::Drawable::createFromSVG (*xml);
    }

    addAndMakeVisible (ttsControls);
    addAndMakeVisible (stepGrid);
    // addAndMakeVisible (timeSection); // hidden — timing row in grid handles per-step division

    // Version label
#ifdef TTSS2_VERSION_STRING
    versionLabel.setText ("v" + juce::String (TTSS2_VERSION_STRING), juce::dontSendNotification);
#else
    versionLabel.setText ("v2.0.0", juce::dontSendNotification);
#endif
    versionLabel.setJustificationType (juce::Justification::bottomRight);
    versionLabel.setColour (juce::Label::textColourId, juce::Colours::grey);
    versionLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (versionLabel);

    startTimerHz (15);
}

void TTSS2AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::white);

    int selectedStep = processorRef.getSelectedStepIndex();
    bool isEditMode = (selectedStep >= 0);

    if (isEditMode)
    {
        // Thought/edit mode — lil bubbles first (underneath), then cloud
        float targetX = stepGrid.getX() + stepGrid.getStepCentreX (selectedStep);
        drawThoughtBubbles (g, targetX);

        if (cloudBubble != nullptr)
        {
            // v2 SVG is 577×393 — centre horizontally, top at y=26
            auto cloudBounds = juce::Rectangle<float> (577.0f, 393.0f)
                                   .withPosition (11.5f, 26.0f);
            cloudBubble->setTransformToFit (cloudBounds, juce::RectanglePlacement::centred);
            cloudBubble->draw (g, 1.0f);
        }
    }
    else
    {
        // Speech/playback mode — oval bubble first, then step tail on top
        // Oval bubble is still in viewBox 0 0 60 80 — scale 10x
        auto bubbleTransform = juce::AffineTransform::scale (10.0f)
                                   .translated (0.0f, -20.0f);
        if (ovalBubble != nullptr)
        {
            ovalBubble->setTransform (bubbleTransform);
            ovalBubble->draw (g, 1.0f);
        }

        // Draw step tail for the currently playing step
        if (processorRef.isSequencerRunning())
        {
            int nowStep = processorRef.getCurrentStep();
            drawStepTail (g, nowStep);
        }
    }
}

void TTSS2AudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Version label at bottom
    versionLabel.setBounds (area.removeFromBottom (18).reduced (8, 0));

    // TTS Controls — top section, inside the speech bubble
    // Positioned to align with proxy: text at ~y100, voice at ~y177, sliders at ~y232-370
    ttsControls.setBounds (70, 80, 460, 310);

    // Step grid — three horizontal rows below the bubble
    stepGrid.setBounds (55, 460, 500, stepGrid.getTotalHeight());

    // Time section — below mutes
    int timeSectionY = 460 + stepGrid.getTotalHeight() + 10;
    timeSection.setBounds (55, timeSectionY, 500, 120);
}

void TTSS2AudioProcessorEditor::timerCallback()
{
    repaint();
}

void TTSS2AudioProcessorEditor::drawThoughtBubbles (juce::Graphics& g, float targetX)
{
    if (lilBubbles == nullptr)
        return;

    // SVG is 76×109. Position so the bottom-centre of the smallest circle
    // aligns with targetX horizontally, bottom at the face row top (~460px).
    // The smallest circle's centre X is at ~32.8 in the 76-wide viewBox,
    // so offset left by that fraction of the rendered width.
    float svgW = 76.0f;
    float svgH = 109.0f;
    float bottomY = 460.0f;
    float smallCircleCxFrac = 32.8f / svgW;

    auto destBounds = juce::Rectangle<float> (svgW, svgH)
                          .withBottomY (bottomY)
                          .withX (targetX - svgW * smallCircleCxFrac);
    lilBubbles->setTransformToFit (destBounds, juce::RectanglePlacement::stretchToFit);
    lilBubbles->draw (g, 1.0f);
}

void TTSS2AudioProcessorEditor::drawStepTail (juce::Graphics& g, int stepIndex)
{
    if (stepIndex < 0 || stepIndex >= 8)
        return;

    if (cachedStepTails[stepIndex] != nullptr)
    {
        cachedStepTails[stepIndex]->setTransform (juce::AffineTransform::scale (10.0f));
        cachedStepTails[stepIndex]->draw (g, 1.0f);
    }
}
