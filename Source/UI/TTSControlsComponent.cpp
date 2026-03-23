#include "TTSControlsComponent.h"

TTSControlsComponent::TTSControlsComponent (TTSS2AudioProcessor& processor)
    : proc (processor)
{
    // Text editor — per-step phrase, large font, centered, no border
    textEditor.setMultiLine (false);
    textEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
    textEditor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    textEditor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    textEditor.setColour (juce::TextEditor::textColourId, juce::Colours::black);
    textEditor.setColour (juce::CaretComponent::caretColourId, juce::Colours::black);
    textEditor.setFont (juce::FontOptions ("Arial", 50.0f, juce::Font::plain));
    textEditor.setJustification (juce::Justification::horizontallyCentred);
    int sel = proc.getSelectedStepIndex();
    textEditor.setText (sel >= 0 ? proc.getStepPhrase (sel) : "", false);
    textEditor.onTextChange = [this]
    {
        int s = proc.getSelectedStepIndex();
        if (s >= 0)
            proc.setStepPhrase (s, textEditor.getText());
    };
    addAndMakeVisible (textEditor);

    // Voice label — hidden, text is baked into voiceBackground SVG
    voiceLabel.setVisible (false);

    voiceBackground = juce::Drawable::createFromImageData (
        BinaryData::voiceBackground_svg, BinaryData::voiceBackground_svgSize);

    // Voice combo — per-step voice
    voiceCombo.addItem ("Loading...", 1);
    voiceCombo.setColour (juce::ComboBox::textColourId, juce::Colours::black);
    voiceCombo.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xFFd0d2d3));
    voiceCombo.setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (voiceCombo);

    voiceCombo.onChange = [this]
    {
        const int selectedItem = voiceCombo.getSelectedItemIndex();
        const auto& voices = proc.getVoices();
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

    // Trim slider — dashed left track, ✂️ handle
    trimLnf.emoji = juce::String::fromUTF8 ("\xe2\x9c\x82\xef\xb8\x8f"); // ✂️
    trimLnf.dashedLeftTrack = true;
    trimLnf.rotationDegrees = 270.0f;
    setupSlider (trimThresholdSlider, trimLnf);

    // Volume slider — SVG speaker icons change with value
    setupSlider (volumeSlider, volumeLnf);
    volSpeakerIcons[0] = juce::Drawable::createFromImageData (BinaryData::speakers01_svg, BinaryData::speakers01_svgSize);
    volSpeakerIcons[1] = juce::Drawable::createFromImageData (BinaryData::speakers02_svg, BinaryData::speakers02_svgSize);
    volSpeakerIcons[2] = juce::Drawable::createFromImageData (BinaryData::speakers03_svg, BinaryData::speakers03_svgSize);
    volSpeakerIcons[3] = juce::Drawable::createFromImageData (BinaryData::speakers04_svg, BinaryData::speakers04_svgSize);
    volSpeakerMute = juce::Drawable::createFromImageData (BinaryData::speakersmute_svg, BinaryData::speakersmute_svgSize);
    volumeLnf.emojiSize = 31.0f; // 70% of 44 — 30% smaller to match bitmap speaker SVGs
    volumeLnf.thumbDrawable = volSpeakerIcons[3].get();

    // APVTS attachments
    rateAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, ParamIDs::rate, rateSlider);
    volumeAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, ParamIDs::volume, volumeSlider);
    trimThresholdAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, ParamIDs::trimThreshold, trimThresholdSlider);

    trimThresholdSlider.onValueChange = [this] { proc.triggerSynthesis(); };

    // Value change listeners for dynamic emoji
    rateSlider.onValueChange = [this] { updateSliderEmoji(); };
    volumeSlider.onValueChange = [this] { updateSliderEmoji(); };

    // Playback label — centered read-only text, same style as text editor
    playbackLabel.setFont (juce::FontOptions ("Arial", 50.0f, juce::Font::plain));
    playbackLabel.setColour (juce::Label::textColourId, juce::Colours::black);
    playbackLabel.setJustificationType (juce::Justification::centred);
    addChildComponent (playbackLabel); // hidden by default

    startTimerHz (10);
    updateSliderEmoji();
}

TTSControlsComponent::~TTSControlsComponent()
{
    rateSlider.setLookAndFeel (nullptr);
    volumeSlider.setLookAndFeel (nullptr);
    trimThresholdSlider.setLookAndFeel (nullptr);
    stopTimer();
}

void TTSControlsComponent::paint (juce::Graphics& g)
{
    bool isEditMode = (proc.getSelectedStepIndex() >= 0);

    if (isEditMode)
    {
        // Dotted underline beneath text editor
        auto textBounds = textEditor.getBounds();
        float underlineY = (float) textBounds.getBottom() - 2.0f;
        float dashLengths[] = { 4.0f, 4.0f };
        g.setColour (juce::Colours::black);
        g.drawDashedLine (juce::Line<float> ((float) textBounds.getX(), underlineY,
                                              (float) textBounds.getRight(), underlineY),
                          dashLengths, 2, 3.0f);

        // Voice row — SVG background
        if (voiceBackground != nullptr)
        {
            auto voiceArea = voiceRowBounds.toFloat();
            voiceBackground->setTransformToFit (voiceArea, juce::RectanglePlacement::centred);
            voiceBackground->draw (g, 1.0f);
        }
    }
}

void TTSControlsComponent::resized()
{
    auto area = getLocalBounds();

    // Playback label — vertically and horizontally centered in the full area
    playbackLabel.setBounds (area.reduced (20, 0));

    // Text input — centered, large, nudged 10px left
    int textH = 60;
    auto textArea = area.removeFromTop (textH).reduced (20, 0).translated (-10, 0);
    textEditor.setBounds (textArea);

    area.removeFromTop (8);

    // Voice row — SVG background with combo overlaying the grey right portion
    // SVG viewBox: 434.0243 x 44.047, grey fill starts at x=147.8054
    int voiceRowH = 44;
    auto voiceRow = area.removeFromTop (voiceRowH).reduced (20, 0).translated (-10, 0);
    // Centre the SVG proportionally within the available width
    float svgAspect = 434.0243f / 44.047f;
    int svgW = juce::jmin (voiceRow.getWidth(), (int) (voiceRowH * svgAspect));
    voiceRowBounds = voiceRow.withSizeKeepingCentre (svgW, voiceRowH);

    // Combo overlays the grey right portion (starts at 147.8/434.0 ≈ 34% from left)
    // Inset so rounded corners of SVG background remain visible
    float comboLeftFrac = 147.8054f / 434.0243f;
    int comboX = voiceRowBounds.getX() + (int) (svgW * comboLeftFrac);
    int comboMargin = 6;
    voiceCombo.setBounds (comboX + 20, voiceRowBounds.getY() + comboMargin,
                          voiceRowBounds.getRight() - comboX - 20 - comboMargin * 2,
                          voiceRowH - comboMargin * 2);

    area.removeFromTop (16);

    // Sliders — stacked, staggered widths, tight vertical spacing
    int sliderH = 50;
    int sliderGap = 0;

    int emojiPad = 40; // extra width each side so emoji isn't clipped at extents
    auto rateRow = area.removeFromTop (sliderH);
    rateSlider.setBounds (rateRow.withSizeKeepingCentre (319 + emojiPad * 2, sliderH));
    area.removeFromTop (sliderGap);
    auto trimRow = area.removeFromTop (sliderH);
    trimThresholdSlider.setBounds (trimRow.withSizeKeepingCentre (340 + emojiPad * 2, sliderH).translated (20, 0));
    area.removeFromTop (sliderGap);
    auto volRow = area.removeFromTop (sliderH);
    volumeSlider.setBounds (volRow.withSizeKeepingCentre (349 + emojiPad * 2, sliderH).translated (50, 0));
}

void TTSControlsComponent::updateSliderEmoji()
{
    // Rate emoji
    float rateNorm = (float) rateSlider.getValue(); // 0-1 from APVTS
    auto& rateEntry = getRateEmojiEntry (rateNorm);
    rateLnf.emoji = juce::String::fromUTF8 (rateEntry.utf8);
    rateLnf.flipEmoji = rateEntry.flip;
    rateSlider.repaint();

    // Volume — swap SVG speaker icon based on value
    float volNorm = (float) volumeSlider.getValue(); // 0-1
    float volPct = volNorm * 100.0f;
    if (volPct <= 0.0f)
        volumeLnf.thumbDrawable = volSpeakerMute.get();
    else if (volPct <= 25.0f)
        volumeLnf.thumbDrawable = volSpeakerIcons[0].get();
    else if (volPct <= 50.0f)
        volumeLnf.thumbDrawable = volSpeakerIcons[1].get();
    else if (volPct <= 75.0f)
        volumeLnf.thumbDrawable = volSpeakerIcons[2].get();
    else
        volumeLnf.thumbDrawable = volSpeakerIcons[3].get();
    volumeSlider.repaint();
}

void TTSControlsComponent::timerCallback()
{
    int selectedStep = proc.getSelectedStepIndex();
    bool isEditMode = (selectedStep >= 0);

    if (selectedStep != lastSelectedStep)
    {
        lastSelectedStep = selectedStep;

        // Toggle visibility: edit controls vs playback label
        textEditor.setVisible (isEditMode);
        // voiceLabel hidden — text baked into voiceBackground SVG
        voiceCombo.setVisible (isEditMode);
        rateSlider.setVisible (isEditMode);
        trimThresholdSlider.setVisible (isEditMode);
        volumeSlider.setVisible (isEditMode);
        playbackLabel.setVisible (! isEditMode);
        repaint(); // redraw SVG background + dotted underline

        if (isEditMode)
        {
            textEditor.setText (proc.getStepPhrase (selectedStep), false);
            textEditor.setEnabled (true);
        }

        if (voicesPopulated && isEditMode)
        {
            const auto& voices = proc.getVoices();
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

    // In playback mode, update label with the currently playing step's phrase
    if (! isEditMode)
    {
        int nowStep = proc.getCurrentStep();
        if (proc.isSequencerRunning() && nowStep >= 0)
            playbackLabel.setText (proc.getStepPhrase (nowStep), juce::dontSendNotification);
        else
            playbackLabel.setText ("", juce::dontSendNotification);
    }

    // Populate voice combo when ready
    if (! voicesPopulated && proc.areVoicesReady())
    {
        voicesPopulated = true;
        voiceCombo.clear();

        const auto& voices = proc.getVoices();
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
