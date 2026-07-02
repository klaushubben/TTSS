#include "VoiceGridComponent.h"
#include "../PluginProcessor.h"
#include <cmath>
#include <limits>

// Emoji helper functions — return UTF-8 encoded juce::Strings
static juce::String emojiFloppy()      { return juce::String::fromUTF8 ("\xF0\x9F\x92\xBE"); }       // 💾 U+1F4BE
static juce::String emojiGrin()        { return juce::String::fromUTF8 ("\xF0\x9F\x98\x80"); }       // 😀 U+1F600
static juce::String emojiThinking()    { return juce::String::fromUTF8 ("\xF0\x9F\xA4\x94"); }       // 🤔 U+1F914
static juce::String emojiSlightSmile() { return juce::String::fromUTF8 ("\xF0\x9F\x99\x82"); }       // 🙂 U+1F642

static void drawImageCentered (juce::Graphics& g,
                               const juce::Image& image,
                               juce::Rectangle<float> area)
{
    if (! image.isValid())
        return;

    const float drawW = image.getWidth() * 0.5f;
    const float drawH = image.getHeight() * 0.5f;
    g.drawImage (image,
                 juce::Rectangle<float> (area.getCentreX() - drawW * 0.5f,
                                         area.getCentreY() - drawH * 0.5f,
                                         drawW,
                                         drawH),
                 juce::RectanglePlacement::stretchToFit);
}

VoiceGridComponent::VoiceGridComponent (TTSS2AudioProcessor& processor)
    : proc (processor)
{
    unmutedIcon    = juce::ImageCache::getFromMemory (BinaryData::unmuted2x_png, BinaryData::unmuted2x_pngSize);
    mutedIcon      = juce::ImageCache::getFromMemory (BinaryData::mutedmonkey2x_png, BinaryData::mutedmonkey2x_pngSize);
    upBtnImg       = juce::ImageCache::getFromMemory (BinaryData::up2x_png, BinaryData::up2x_pngSize);
    downBtnImg     = juce::ImageCache::getFromMemory (BinaryData::down2x_png, BinaryData::down2x_pngSize);
    layerOptionImg = juce::ImageCache::getFromMemory (BinaryData::layers2x_png, BinaryData::layers2x_pngSize);
    retrigOptionImg= juce::ImageCache::getFromMemory (BinaryData::retrig2x_png, BinaryData::retrig2x_pngSize);

    for (int i = 0; i < maxSteps; ++i)
    {
        voiceVolSliders[i].setSliderStyle (juce::Slider::LinearVertical);
        voiceVolSliders[i].setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        voiceVolSliders[i].setLookAndFeel (&voiceVolLnf);
        addAndMakeVisible (voiceVolSliders[i]);
        voiceVolAttach[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            proc.apvts, ParamIDs::voiceVolume (i), voiceVolSliders[i]);
    }

    startTimerHz (30);
}

VoiceGridComponent::~VoiceGridComponent()
{
    for (int i = 0; i < maxSteps; ++i)
        voiceVolSliders[i].setLookAndFeel (nullptr);
    stopTimer();
}

void VoiceGridComponent::resized()
{
    int volY = getMuteRowY() + muteRowHeight + volGap;
    const float colW = getVoicePitch();
    const int sliderW = juce::jmax (1, juce::roundToInt (colW * volumeHandleWidthRatio));

    for (int i = 0; i < maxSteps; ++i)
    {
        const float centreX = getStepCentreX (i);
        int x = juce::roundToInt (centreX - sliderW * 0.5f);
        voiceVolSliders[i].setBounds (x, volY, sliderW, volRowHeight);
    }
}

float VoiceGridComponent::getStepCentreX (int stepIndex) const
{
    return getVoicesBgOffsetX() + firstVoiceCentreInBg + getVoicePitch() * (float) stepIndex;
}

float VoiceGridComponent::getVoicesBgOffsetX() const
{
    return ((float) getWidth() - voicesBgWidth) * 0.5f;
}

float VoiceGridComponent::getVoicePitch() const
{
    return voicePitchInBg + (rightmostVoiceNudge / (float) (maxSteps - 1));
}

int VoiceGridComponent::getVoiceColumnAtX (float x) const
{
    int bestIndex = -1;
    float bestDistance = std::numeric_limits<float>::max();

    for (int i = 0; i < maxSteps; ++i)
    {
        const float distance = std::abs (x - getStepCentreX (i));
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestIndex = i;
        }
    }

    return bestDistance <= getVoicePitch() * 0.5f ? bestIndex : -1;
}

juce::String VoiceGridComponent::midiNoteToName (int noteNumber)
{
    static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    int clamped = juce::jlimit (0, 127, noteNumber);
    int octave = (clamped / 12) - 1;
    return juce::String (noteNames[clamped % 12]) + juce::String (octave);
}

void VoiceGridComponent::paint (juce::Graphics& g)
{
    const float colW = getVoicePitch();

    // === Row 1: Voice emoji (track select) — all 8 always visible ===
    int faceY = getFaceRowY();
    float faceSize = (float) faceRowHeight - 4.0f;

    for (int i = 0; i < maxSteps; ++i)
    {
        float cx = getStepCentreX (i);
        float cy = (float) faceY + (float) faceRowHeight * 0.5f;

        bool isSelected = proc.isVoiceInGroup (i);
        bool isVoicePlaying = proc.isVoicePlaying (i);
        bool isRendering = proc.isStepRendering (i);

        // Determine face emoji (priority order)
        juce::String face;
        if (isRendering)
            face = emojiFloppy();
        else if (isVoicePlaying)
            face = emojiGrin();
        else if (isSelected)
            face = emojiThinking();
        else
            face = emojiSlightSmile();

        float drawSize = faceSize;
        auto bounds = juce::Rectangle<float> (drawSize, drawSize).withCentre ({ cx, cy });
        g.setFont (juce::FontOptions (drawSize * 0.85f));
        g.drawText (face, bounds, juce::Justification::centred, false);
    }

    // === Row 2: Mutes (🔈/🔊/🔇) — all 8 always visible ===
    int muteY = getMuteRowY();

    for (int i = 0; i < maxSteps; ++i)
    {
        float cx = getStepCentreX (i);
        float cy = (float) muteY + (float) muteRowHeight * 0.5f;
        float iconSize = (float) muteRowHeight * 0.8f;
        auto bounds = juce::Rectangle<float> (iconSize, iconSize)
                          .withCentre ({ cx, cy });

        bool isMuted = proc.apvts.getRawParameterValue (ParamIDs::stepEnabled (i))->load() < 0.5f;
        drawImageCentered (g, isMuted ? mutedIcon : unmutedIcon, bounds);
    }

    // === Note section: up btn / label / down btn ===
    int noteY     = muteY + muteRowHeight + volGap + volRowHeight + noteGap;
    int labelY    = noteY  + upBtnH + noteSubGap;
    int downBtnY  = labelY + noteLabelH + noteSubGap;

    for (int i = 0; i < maxSteps; ++i)
    {
        float cx = getStepCentreX (i);
        int midiNote = (int) proc.apvts.getRawParameterValue (ParamIDs::voiceMidiNote (i))->load();

        // Up button
        drawImageCentered (g, upBtnImg, juce::Rectangle<float> (cx - 12.0f, (float) noteY, 24.0f, (float) upBtnH));

        // Note label — black box background, white text
        auto noteLabelRect = juce::Rectangle<float> (24.0f, (float) noteLabelH)
                                 .withCentre ({ cx, (float) labelY + noteLabelH * 0.5f });
        g.setColour (juce::Colours::black);
        g.fillRect (noteLabelRect);
        g.setFont (juce::FontOptions ("Arial Narrow", 16.0f, juce::Font::bold));
        g.setColour (juce::Colours::white);
        g.drawText (midiNoteToName (midiNote), noteLabelRect, juce::Justification::centred, false);

        // Down button
        drawImageCentered (g, downBtnImg, juce::Rectangle<float> (cx - 12.0f, (float) downBtnY, 24.0f, (float) downBtnH));
    }

    // === Retrigger: layer_option / retrig_option PNG ===
    int retrigY = downBtnY + downBtnH + retriggerGap;

    for (int i = 0; i < maxSteps; ++i)
    {
        float cx = getStepCentreX (i);
        bool retrigger = proc.apvts.getRawParameterValue (ParamIDs::voiceRetrigger (i))->load() > 0.5f;
        drawImageCentered (g,
                           retrigger ? retrigOptionImg : layerOptionImg,
                           juce::Rectangle<float> (cx - retriggerRowHeight * 0.5f,
                                                   (float) retrigY,
                                                   (float) retriggerRowHeight,
                                                   (float) retriggerRowHeight));
    }
}

void VoiceGridComponent::mouseDown (const juce::MouseEvent& e)
{
    const int clickedCol = getVoiceColumnAtX ((float) e.x);

    if (clickedCol < 0 || clickedCol >= maxSteps)
        return;

    int faceY = getFaceRowY();
    int muteY = getMuteRowY();
    int noteY    = muteY + muteRowHeight + volGap + volRowHeight + noteGap;
    int downBtnY = noteY + upBtnH + noteSubGap + noteLabelH + noteSubGap;
    int retrigY  = downBtnY + downBtnH + retriggerGap;

    if (e.y < faceY + faceRowHeight)
    {
        // Face row — selection with shift for grouping
        if (e.mods.isShiftDown() && proc.getSelectedStepIndex() >= 0)
        {
            // Shift+click: add/toggle voice in group
            if (proc.isVoiceInGroup (clickedCol))
            {
                // Don't allow removing the primary voice via shift+click
                if (clickedCol != proc.getSelectedStepIndex())
                    proc.setSelectedStepIndex (proc.getSelectedStepIndex()); // reset to single
            }
            else
                proc.addVoiceToSelection (clickedCol);
        }
        else
        {
            // Normal click: single select (toggle)
            int currentSel = proc.getSelectedStepIndex();
            if (currentSel == clickedCol)
                proc.setSelectedStepIndex (-1);
            else
                proc.setSelectedStepIndex (clickedCol);
        }
    }
    else if (e.y >= muteY && e.y < muteY + muteRowHeight)
    {
        // Mute row — toggle voice enabled
        auto* param = proc.apvts.getParameter (ParamIDs::stepEnabled (clickedCol));
        if (param != nullptr)
        {
            float current = param->getValue();
            param->beginChangeGesture();
            param->setValueNotifyingHost (current > 0.5f ? 0.0f : 1.0f);
            param->endChangeGesture();
        }
    }
    else if ((e.y >= noteY && e.y < noteY + upBtnH) ||
             (e.y >= downBtnY && e.y < downBtnY + downBtnH))
    {
        // Up button increments, down button decrements MIDI note
        bool increment = (e.y < downBtnY);
        int currentNote = (int) proc.apvts.getRawParameterValue (ParamIDs::voiceMidiNote (clickedCol))->load();
        int newNote = juce::jlimit (0, 127, currentNote + (increment ? 1 : -1));
        if (newNote != currentNote)
        {
            auto* param = proc.apvts.getParameter (ParamIDs::voiceMidiNote (clickedCol));
            if (param != nullptr)
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (param->convertTo0to1 ((float) newNote));
                param->endChangeGesture();
            }
        }
    }
    else if (e.y >= retrigY && e.y < retrigY + retriggerRowHeight)
    {
        // Retrigger row — toggle
        auto* param = proc.apvts.getParameter (ParamIDs::voiceRetrigger (clickedCol));
        if (param != nullptr)
        {
            float current = param->getValue();
            param->beginChangeGesture();
            param->setValueNotifyingHost (current > 0.5f ? 0.0f : 1.0f);
            param->endChangeGesture();
        }
    }
}

void VoiceGridComponent::timerCallback()
{
    int selected = proc.getSelectedStepIndex();
    uint32_t activeVoiceMask = proc.getActiveVoiceMask();
    uint8_t groupMask = proc.getSelectedVoiceMask();

    if (selected != lastSelectedStep || activeVoiceMask != lastActiveVoiceMask || groupMask != lastGroupMask)
    {
        lastSelectedStep = selected;
        lastActiveVoiceMask = activeVoiceMask;
        lastGroupMask = groupMask;
        repaint();
    }
}
