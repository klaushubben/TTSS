#include "TTSControlsComponent.h"

TTSControlsComponent::TTSControlsComponent (TTSS2AudioProcessor& processor)
    : proc (processor)
{
    // VOICE label (hidden — kept for layout reference)
    voiceLabel.setText ("VOICE", juce::dontSendNotification);
    voiceLabel.setFont (juce::FontOptions ("Arial Narrow", 14.0f, juce::Font::bold));
    voiceLabel.setColour (juce::Label::textColourId, juce::Colour (0xFF231f20));
    voiceLabel.setJustificationType (juce::Justification::centredLeft);

    // Voice combo — per-step voice
    voiceCombo.addItem ("Loading...", 1);
    voiceCombo.setColour (juce::ComboBox::textColourId, juce::Colour (0xFF231f20));
    voiceCombo.setColour (juce::ComboBox::backgroundColourId, juce::Colours::white);
    voiceCombo.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xFF231f20));
    addAndMakeVisible (voiceCombo);

    // Generate button
    {
        auto enabled = juce::ImageCache::getFromMemory (BinaryData::generate_enabled2x_png, BinaryData::generate_enabled2x_pngSize);
        auto disabled = juce::ImageCache::getFromMemory (BinaryData::generate_disabled2x_png, BinaryData::generate_disabled2x_pngSize);
        generateButton.setImages (false, true, true,
                                  enabled, 0.5f, {},
                                  enabled, 0.5f, {},
                                  disabled, 0.5f, {});
    }
    generateButton.onClick = [this] { proc.triggerSynthesis(); };
    addAndMakeVisible (generateButton);

    // SAYS label (hidden — kept for layout reference)
    saysLabel.setText ("SAYS", juce::dontSendNotification);
    saysLabel.setFont (juce::FontOptions ("Arial Narrow", 14.0f, juce::Font::bold));
    saysLabel.setColour (juce::Label::textColourId, juce::Colour (0xFF231f20));
    saysLabel.setJustificationType (juce::Justification::centredLeft);

    // Text editor — per-step phrase, always editable when visible
    textEditor.setMultiLine (false);
    textEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    textEditor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    textEditor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    textEditor.setColour (juce::TextEditor::textColourId, juce::Colours::black);
    textEditor.setColour (juce::CaretComponent::caretColourId, juce::Colours::black);
    textEditor.setFont (juce::FontOptions ("Arial", 36.0f, juce::Font::plain));
    textEditor.setJustification (juce::Justification::centredLeft);
    int sel = proc.getSelectedStepIndex();
    textEditor.setText (sel >= 0 ? proc.getStepPhrase (sel) : "", false);
    textEditor.onTextChange = [this]
    {
        int s = proc.getSelectedStepIndex();
        if (s >= 0)
            proc.setStepPhrase (s, textEditor.getText());
    };
    textEditor.onEscapeKey = [this]
    {
        int s = proc.getSelectedStepIndex();
        if (s >= 0)
            textEditor.setText (proc.getStepPhrase (s), false);
        textEditor.giveAwayKeyboardFocus();
    };
    addAndMakeVisible (textEditor);

    voiceCombo.onChange = [this]
    {
        const int selectedItem = voiceCombo.getSelectedItemIndex();
        const auto voices = proc.getVoices();
        int s = proc.getSelectedStepIndex();
        if (s >= 0 && selectedItem >= 0 && selectedItem < (int) voices.size())
            proc.setStepVoiceId (s, voices[(size_t) selectedItem].identifier);
    };

    // Slider setup — no text boxes, emoji LookAndFeel
    auto setupSlider = [this] (juce::Slider& slider, EmojiSliderLookAndFeel& lnf)
    {
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        slider.setLookAndFeel (&lnf);
        addAndMakeVisible (slider);
    };

    // Rate slider — emoji changes with value, some flipped
    rateLnf.emoji = juce::String::fromUTF8 ("\xF0\x9F\xA6\x8E"); // default 🦎
    rateLnf.emojiSize = 46.0f; // 80% of default 58
    setupSlider (rateSlider, rateLnf);

    // Pitch slider — 🎵 handle
    pitchLnf.emoji = juce::String::fromUTF8 ("\xF0\x9F\x8E\xB5"); // 🎵
    pitchLnf.emojiSize = 46.0f;
    setupSlider (pitchSlider, pitchLnf);

    // Trim slider — dashed left track, ✂️ handle
    trimLnf.emoji = juce::String::fromUTF8 ("\xe2\x9c\x82\xef\xb8\x8f"); // ✂️
    trimLnf.dashedLeftTrack = true;
    trimLnf.rotationDegrees = 270.0f;
    setupSlider (trimMsSlider, trimLnf);

    // APVTS attachments
    rateAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, ParamIDs::rate, rateSlider);
    pitchAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, ParamIDs::pitch, pitchSlider);
    trimMsAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, ParamIDs::trimMs, trimMsSlider);

    // Re-render on drag end for params that affect synthesis
    rateSlider.onDragEnd = [this] { proc.triggerSynthesis(); };
    pitchSlider.onDragEnd = [this] { proc.triggerSynthesis(); };

    // Value change listeners for dynamic emoji + readouts + group sync
    rateSlider.onValueChange = [this] {
        proc.syncGroupedVoices();
        updateSliderEmoji();
        rateReadout.setText (juce::String ((int) (rateSlider.getValue() * 100.0f)) + "%", juce::dontSendNotification);
    };
    pitchSlider.onValueChange = [this] {
        proc.syncGroupedVoices();
        updateSliderEmoji();
        pitchReadout.setText (juce::String (pitchSlider.getValue(), 2) + "x", juce::dontSendNotification);
    };
    trimMsSlider.onValueChange = [this] {
        proc.syncGroupedVoices();
        updateSliderEmoji();
        trimReadout.setText (juce::String ((int) trimMsSlider.getValue()) + " MS", juce::dontSendNotification);
    };

    // Range labels — right of each slider, init to max range text, update to value on move
    auto setupReadout = [this] (juce::Label& label, const juce::String& initText)
    {
        label.setText (initText, juce::dontSendNotification);
        label.setFont (juce::FontOptions ("Arial Narrow", 14.0f, juce::Font::bold));
        label.setColour (juce::Label::textColourId, juce::Colour (0xFF231f20));
        label.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (label);
    };
    setupReadout (rateReadout,  "FAST");
    setupReadout (pitchReadout, "HIGH");
    setupReadout (trimReadout,  "200 MS");

    // Playback label — centered read-only text showing the first actively playing phrase
    playbackLabel.setFont (juce::FontOptions ("Arial", 70.0f, juce::Font::bold));
    playbackLabel.setColour (juce::Label::textColourId, juce::Colours::black);
    playbackLabel.setJustificationType (juce::Justification::left);
    addChildComponent (playbackLabel); // hidden by default

    startTimerHz (10);
    updateSliderEmoji();
}


TTSControlsComponent::~TTSControlsComponent()
{
    rateSlider.setLookAndFeel (nullptr);
    pitchSlider.setLookAndFeel (nullptr);
    trimMsSlider.setLookAndFeel (nullptr);
    stopTimer();
}

void TTSControlsComponent::paint (juce::Graphics& g)
{
    if (proc.getSelectedStepIndex() < 0)
        return;

    // Dotted underline beneath text editor (proxy: border-top: 3px dotted #000)
    auto textBounds = textEditor.getBounds();
    float underlineY = (float) textBounds.getBottom() + 1.0f;
    float dashLengths[] = { 4.0f, 4.0f };
    g.setColour (juce::Colours::black);
    g.drawDashedLine (juce::Line<float> ((float) textBounds.getX(), underlineY,
                                         (float) textBounds.getRight(), underlineY),
                      dashLengths, 2, 3.0f);
}

void TTSControlsComponent::resized()
{
    // All positions are absolute within (0, 0, 600, 380).
    // Track/underline geometry: left edge at x=100, width=350 (right edge at x=450).
    constexpr int inputOffsetY  = -5;
    constexpr int sliderLift    = 3;
    constexpr int trackX        = 100;
    constexpr int trackWidth    = 350;
    constexpr int readoutGap    = 10;
    constexpr int readoutX      = trackX + trackWidth + readoutGap;  // 460
    constexpr int readoutW      = 50;
    // Slider bounds are wider than track so the emoji thumb isn't clipped at extents.
    // pad = emojiSize * 0.5f, inset by getSliderLayout. Rate/pitch: emojiSize=46 → pad=23. Trim: 58 → 29.
    constexpr int padRP         = 23;
    constexpr int padTrim       = 29;

    // Playback label — centred in the cloud area
    playbackLabel.setBounds (48, 60, 504, 200);

    // Voice row
    voiceLabel.setBounds  (43, 37, 55, 30);
    voiceCombo.setBounds  (98, 39, 337, 26);

    // Generate button: right:50, top:42, width:56, height:72
    generateButton.setBounds (494, 57, 56, 72);

    // SAYS label + text editor: track starts at trackX, width=trackWidth
    saysLabel.setBounds  (43, 93, 55, 30);
    textEditor.setBounds (trackX, 85 + inputOffsetY, trackWidth, 45);

    // Sliders: component bounds extend past track by emoji pad on each side
    rateSlider.setBounds   (trackX - padRP,   157 + inputOffsetY - sliderLift, trackWidth + 2 * padRP,   40);
    pitchSlider.setBounds  (trackX - padRP,   197 + inputOffsetY - sliderLift, trackWidth + 2 * padRP,   40);
    trimMsSlider.setBounds (trackX - padTrim, 237 + inputOffsetY - sliderLift, trackWidth + 2 * padTrim, 40);

    rateReadout.setBounds  (readoutX, 157 + inputOffsetY - sliderLift, readoutW, 40);
    pitchReadout.setBounds (readoutX, 197 + inputOffsetY - sliderLift, readoutW, 40);
    trimReadout.setBounds  (readoutX, 237 + inputOffsetY - sliderLift, readoutW, 40);
}

void TTSControlsComponent::updateSliderEmoji()
{
    // Rate emoji
    float rateNorm = (float) rateSlider.getValue(); // 0-1 from APVTS
    auto& rateEntry = getRateEmojiEntry (rateNorm);
    rateLnf.emoji = juce::String::fromUTF8 (rateEntry.utf8);
    rateLnf.flipEmoji = rateEntry.flip;
    rateSlider.repaint();

    // Readout labels
}

void TTSControlsComponent::timerCallback()
{
    int selectedStep = proc.getSelectedStepIndex();
    bool isEditMode = (selectedStep >= 0);

    uint8_t groupMask = proc.getSelectedVoiceMask();
    bool groupChanged = (groupMask != lastGroupMask);
    if (selectedStep != lastSelectedStep || groupChanged)
    {
        lastSelectedStep = selectedStep;
        lastGroupMask = groupMask;

        // Toggle visibility: edit controls vs playback label
        voiceCombo.setVisible    (isEditMode);
        generateButton.setVisible(isEditMode);
        textEditor.setVisible    (isEditMode);
        rateSlider.setVisible    (isEditMode);
        pitchSlider.setVisible   (isEditMode);
        trimMsSlider.setVisible  (isEditMode);
        rateReadout.setVisible   (isEditMode);
        pitchReadout.setVisible  (isEditMode);
        trimReadout.setVisible   (isEditMode);
        playbackLabel.setVisible (! isEditMode);
        repaint();

        if (isEditMode)
            textEditor.setText (proc.getStepPhrase (selectedStep), false);

        if (voicesPopulated && isEditMode)
        {
            const auto voices = proc.getVoices();
            const auto stepVoiceId = proc.getStepVoiceId (selectedStep);
            int selectedIndex = 0;
            for (int i = 0; i < (int) voices.size(); ++i)
            {
                if (voices[(size_t) i].identifier == stepVoiceId)
                {
                    selectedIndex = i;
                    break;
                }
            }
            voiceCombo.setSelectedItemIndex (selectedIndex, juce::dontSendNotification);
        }
    }

    // In playback mode, show phrase of the first voice currently playing
    if (! isEditMode)
    {
        const uint32_t activeMask = proc.getActiveVoiceMask();
        juce::String activePhrase;
        for (int i = 0; i < maxSteps; ++i)
        {
            if ((activeMask & (1u << i)) != 0)
            {
                activePhrase = proc.getStepPhrase (i);
                break;
            }
        }
        playbackLabel.setText (activePhrase, juce::dontSendNotification);
    }

    // Populate voice combo when ready
    if (! voicesPopulated && proc.areVoicesReady())
    {
        voicesPopulated = true;
        voiceCombo.clear();

        const auto voices = proc.getVoices();
        for (int i = 0; i < (int) voices.size(); ++i)
            voiceCombo.addItem (voices[(size_t) i].name, i + 1);

        if (! voices.empty())
        {
            int selectedIndex = 0;
            int s = proc.getSelectedStepIndex();
            if (s >= 0)
            {
                const auto stepVoiceId = proc.getStepVoiceId (s);
                if (stepVoiceId.isNotEmpty())
                {
                    for (int i = 0; i < (int) voices.size(); ++i)
                    {
                        if (voices[(size_t) i].identifier == stepVoiceId)
                        {
                            selectedIndex = i;
                            break;
                        }
                    }
                }
            }
            voiceCombo.setSelectedItemIndex (selectedIndex, juce::dontSendNotification);
        }
    }

    updateSliderEmoji();
}
