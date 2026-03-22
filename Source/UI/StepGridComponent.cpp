#include "StepGridComponent.h"
#include "../PluginProcessor.h"

// Emoji helper functions — return UTF-8 encoded juce::Strings
static juce::String emojiSleeping()    { return juce::String::fromUTF8 ("\xF0\x9F\x98\xB4"); }       // 😴 U+1F634
static juce::String emojiFloppy()      { return juce::String::fromUTF8 ("\xF0\x9F\x92\xBE"); }       // 💾 U+1F4BE
static juce::String emojiZipper()      { return juce::String::fromUTF8 ("\xF0\x9F\xA4\x90"); }       // 🤐 U+1F910
static juce::String emojiGrin()        { return juce::String::fromUTF8 ("\xF0\x9F\x98\x80"); }       // 😀 U+1F600
static juce::String emojiThinking()    { return juce::String::fromUTF8 ("\xF0\x9F\xA4\x94"); }       // 🤔 U+1F914
static juce::String emojiSlightSmile() { return juce::String::fromUTF8 ("\xF0\x9F\x99\x82"); }       // 🙂 U+1F642
static juce::String emojiRightArrow()  { return juce::String::fromUTF8 ("\xe2\x9e\xa1\xef\xb8\x8f"); } // ➡️ U+27A1+FE0F
static juce::String emojiReturn()      { return juce::String::fromUTF8 ("\xe2\x86\xa9\xef\xb8\x8f"); } // ↩️ U+21A9+FE0F
static juce::String emojiSpeakerOff()  { return juce::String::fromUTF8 ("\xF0\x9F\x94\x87"); }       // 🔇 U+1F507
static juce::String emojiSpeaker()     { return juce::String::fromUTF8 ("\xF0\x9F\x94\x88"); }       // 🔈 U+1F508
static juce::String emojiSpeakerLoud() { return juce::String::fromUTF8 ("\xF0\x9F\x94\x8A"); }       // 🔊 U+1F50A

StepGridComponent::StepGridComponent (TTSS2AudioProcessor& processor)
    : proc (processor)
{
    nextIcon = juce::Drawable::createFromImageData (BinaryData::Next_svg, BinaryData::Next_svgSize);
    loopIcon = juce::Drawable::createFromImageData (BinaryData::Loop_svg, BinaryData::Loop_svgSize);
    speakerIcons[0] = juce::Drawable::createFromImageData (BinaryData::speakers01_svg, BinaryData::speakers01_svgSize);
    speakerIcons[1] = juce::Drawable::createFromImageData (BinaryData::speakers02_svg, BinaryData::speakers02_svgSize);
    speakerIcons[2] = juce::Drawable::createFromImageData (BinaryData::speakers03_svg, BinaryData::speakers03_svgSize);
    speakerIcons[3] = juce::Drawable::createFromImageData (BinaryData::speakers04_svg, BinaryData::speakers04_svgSize);
    speakerMuteIcon = juce::Drawable::createFromImageData (BinaryData::speakersmute_svg, BinaryData::speakersmute_svgSize);
    startTimerHz (30);
}

StepGridComponent::~StepGridComponent()
{
    stopTimer();
}

float StepGridComponent::getStepCentreX (int stepIndex) const
{
    float colW = (float) getWidth() / (float) maxSteps;
    return colW * (float) stepIndex + colW * 0.5f;
}

void StepGridComponent::paint (juce::Graphics& g)
{
    int numSteps = (int) proc.apvts.getRawParameterValue (ParamIDs::numSteps)->load();
    int selectedStep = proc.getSelectedStepIndex();
    int nowStep = proc.getCurrentStep();
    bool running = proc.isSequencerRunning();

    float colW = (float) getWidth() / (float) maxSteps;

    // === Row 1: Face emoji (track select) ===
    int faceY = getFaceRowY();
    float faceSize = (float) faceRowHeight - 4.0f;

    for (int i = 0; i < maxSteps; ++i)
    {
        float cx = colW * (float) i + colW * 0.5f;
        float cy = (float) faceY + (float) faceRowHeight * 0.5f;

        bool isActive = (i < numSteps);
        bool isSelected = (i == selectedStep);
        bool isPlaying = (running && i == nowStep && isActive);
        bool isMuted = isActive && proc.apvts.getRawParameterValue (ParamIDs::stepEnabled (i))->load() < 0.5f;
        bool isRendering = isActive && proc.isStepRendering (i);

        // Determine face emoji (priority order)
        juce::String face;
        if (! isActive)
            face = isSelected ? emojiThinking() : emojiSleeping();
        else if (isRendering)
            face = emojiFloppy();
        else if (isMuted)
            face = (isSelected && ! isPlaying) ? emojiThinking() : emojiZipper();
        else if (isPlaying)
            face = emojiGrin();
        else if (isSelected)
            face = emojiThinking();
        else
            face = emojiSlightSmile();

        // Draw emoji — inactive steps (sleeping/thinking) are 20% smaller
        float drawSize = isActive ? faceSize : faceSize * 0.8f;
        auto bounds = juce::Rectangle<float> (drawSize, drawSize).withCentre ({ cx, cy });
        g.setFont (juce::FontOptions (drawSize * 0.85f));
        g.drawText (face, bounds, juce::Justification::centred, false);
    }

    // === Row 2: NumSteps (➡️/↩/✕) ===
    int nsY = faceY + faceRowHeight + faceToNsGap;

    for (int i = 0; i < maxSteps; ++i)
    {
        float cx = colW * (float) i + colW * 0.5f;
        float cy = (float) nsY + (float) numStepsRowHeight * 0.5f;
        auto bounds = juce::Rectangle<float> ((float) numStepsRowHeight, (float) numStepsRowHeight)
                          .withCentre ({ cx, cy });

        if (i < numSteps - 1)
        {
            if (nextIcon != nullptr)
            {
                nextIcon->setTransformToFit (bounds, juce::RectanglePlacement::centred);
                nextIcon->draw (g, 1.0f);
            }
        }
        else if (i == numSteps - 1)
        {
            if (loopIcon != nullptr)
            {
                loopIcon->setTransformToFit (bounds, juce::RectanglePlacement::centred);
                loopIcon->draw (g, 1.0f);
            }
        }
        else
        {
            // Inactive — draw grey ✕
            g.setColour (juce::Colour (0xFF4d5357));
            g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
            g.drawText (juce::CharPointer_UTF8 ("\xe2\x9c\x95"), bounds, juce::Justification::centred, false);
        }
    }

    // === Row 3: Mutes (🔈/🔊/🔇) — hidden for inactive steps ===
    int muteY = nsY + numStepsRowHeight + muteGap;

    for (int i = 0; i < maxSteps; ++i)
    {
        if (i >= numSteps)
            continue; // Hidden for inactive steps

        float cx = colW * (float) i + colW * 0.5f;
        float cy = (float) muteY + (float) muteRowHeight * 0.5f;
        float iconSize = (float) muteRowHeight * 0.8f;
        auto bounds = juce::Rectangle<float> (iconSize, iconSize)
                          .withCentre ({ cx, cy });

        bool isMuted = proc.apvts.getRawParameterValue (ParamIDs::stepEnabled (i))->load() < 0.5f;
        bool isPlaying = (running && i == nowStep);

        juce::Drawable* icon = nullptr;
        if (isMuted)
            icon = speakerMuteIcon.get();
        else if (isPlaying)
            icon = speakerIcons[3].get(); // speakers-04 (loud)
        else
            icon = speakerIcons[0].get(); // speakers-01 (low)

        if (icon != nullptr)
        {
            icon->setTransformToFit (bounds, juce::RectanglePlacement::centred);
            icon->draw (g, 1.0f);
        }
    }
}

void StepGridComponent::mouseDown (const juce::MouseEvent& e)
{
    int numSteps = (int) proc.apvts.getRawParameterValue (ParamIDs::numSteps)->load();
    float colW = (float) getWidth() / (float) maxSteps;
    int clickedCol = (int) ((float) e.x / colW);

    if (clickedCol < 0 || clickedCol >= maxSteps)
        return;

    int faceY = getFaceRowY();
    int nsY = faceY + faceRowHeight + faceToNsGap;
    int muteY = nsY + numStepsRowHeight + muteGap;

    if (e.y < faceY + faceRowHeight)
    {
        // Face row — toggle selection (nullable), all steps clickable including sleeping
        int currentSel = proc.getSelectedStepIndex();
        if (currentSel == clickedCol)
            proc.setSelectedStepIndex (-1); // Deselect
        else
            proc.setSelectedStepIndex (clickedCol);
    }
    else if (e.y >= nsY && e.y < nsY + numStepsRowHeight)
    {
        // NumSteps row — set numSteps to clickedCol + 1
        int newNumSteps = clickedCol + 1;
        auto* param = proc.apvts.getParameter (ParamIDs::numSteps);
        if (param != nullptr)
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) newNumSteps));
            param->endChangeGesture();
        }
    }
    else if (e.y >= muteY && e.y < muteY + muteRowHeight)
    {
        // Mute row — toggle step enabled
        if (clickedCol < numSteps)
        {
            auto* param = proc.apvts.getParameter (ParamIDs::stepEnabled (clickedCol));
            if (param != nullptr)
            {
                float current = param->getValue();
                param->beginChangeGesture();
                param->setValueNotifyingHost (current > 0.5f ? 0.0f : 1.0f);
                param->endChangeGesture();
            }
        }
    }
}

void StepGridComponent::timerCallback()
{
    int step = proc.getCurrentStep();
    int selected = proc.getSelectedStepIndex();
    int num = (int) proc.apvts.getRawParameterValue (ParamIDs::numSteps)->load();

    if (step != lastCurrentStep || selected != lastSelectedStep || num != lastNumSteps)
    {
        lastCurrentStep = step;
        lastSelectedStep = selected;
        lastNumSteps = num;
        repaint();
    }
}
