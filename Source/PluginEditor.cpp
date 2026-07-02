#include "PluginEditor.h"

TTSS2AudioProcessorEditor::TTSS2AudioProcessorEditor (TTSS2AudioProcessor& p)
    : AudioProcessorEditor (p),
      processorRef (p),
      ttsControls (p),
      voiceGrid (p)
{
    setSize (600, 780);

    bgGridpaper = juce::ImageCache::getFromMemory (BinaryData::gridpaper_bg_png, BinaryData::gridpaper_bg_pngSize);
    underCloud = juce::ImageCache::getFromMemory (BinaryData::under_cloud2x_png, BinaryData::under_cloud2x_pngSize);
    bubblesOverlay = juce::ImageCache::getFromMemory (BinaryData::lilbubbles2x_png, BinaryData::lilbubbles2x_pngSize);
    paramsOverlay = juce::ImageCache::getFromMemory (BinaryData::params_bg2x_png, BinaryData::params_bg2x_pngSize);
    voicesBackground = juce::ImageCache::getFromMemory (BinaryData::voices_bg2x_png, BinaryData::voices_bg2x_pngSize);

    addAndMakeVisible (ttsControls);
    addAndMakeVisible (voiceGrid);

    // Version label
#ifdef TTSS2_VERSION_STRING
    versionLabel.setText ("v" + juce::String (TTSS2_VERSION_STRING), juce::dontSendNotification);
#else
    versionLabel.setText ("v3.0.0", juce::dontSendNotification);
#endif
    versionLabel.setJustificationType (juce::Justification::bottomRight);
    versionLabel.setColour (juce::Label::textColourId, juce::Colours::grey);
    versionLabel.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (versionLabel);

    startTimerHz (15);
}

void TTSS2AudioProcessorEditor::paint (juce::Graphics& g)
{
    // Layer 1: gridpaper — tiled across full window
    if (bgGridpaper.isValid())
    {
        int tw = bgGridpaper.getWidth();
        int th = bgGridpaper.getHeight();
        for (int y = 0; y < getHeight(); y += th)
            for (int x = 0; x < getWidth(); x += tw)
                g.drawImageAt (bgGridpaper, x, y);
    }
    else
    {
        g.fillAll (juce::Colours::white);
    }

    // Layer 2: under cloud @2x PNG — drawn at half-size, bottom-anchored at y:380
    if (underCloud.isValid())
    {
        const float drawW = underCloud.getWidth() * 0.5f;
        const float drawH = underCloud.getHeight() * 0.5f;
        g.drawImage (underCloud,
                     juce::Rectangle<float> (0.0f,
                                             380.0f - drawH,
                                             drawW,
                                             drawH),
                     juce::RectanglePlacement::stretchToFit);
    }

    // Layer 3: lilbubbles @2x PNG — drawn at half-size, centred on selected voice column
    int selectedStep = processorRef.getSelectedStepIndex();
    if (selectedStep >= 0 && bubblesOverlay.isValid())
    {
        float cx = voiceGrid.getX() + voiceGrid.getStepCentreX (selectedStep);
        const float drawW = bubblesOverlay.getWidth() * 0.5f;
        const float drawH = bubblesOverlay.getHeight() * 0.5f;
        const float drawX = cx - drawW * 0.5f;
        constexpr float drawY = 310.0f;
        g.drawImage (bubblesOverlay,
                     juce::Rectangle<float> (drawX,
                                             drawY,
                                             drawW,
                                             drawH),
                     juce::RectanglePlacement::stretchToFit);
    }

    // Layer 4: params bg @2x PNG — drawn at half-size at origin
    if (paramsOverlay.isValid())
    {
        const float drawW = paramsOverlay.getWidth() * 0.5f;
        const float drawH = paramsOverlay.getHeight() * 0.5f;
        g.drawImage (paramsOverlay,
                     juce::Rectangle<float> (0.0f, 0.0f,
                                             drawW,
                                             drawH),
                     juce::RectanglePlacement::stretchToFit);
    }

    // Layer 5: voices bg @2x PNG — drawn at half-size behind the voice grid
    if (voicesBackground.isValid())
    {
        const float drawW = voicesBackground.getWidth() * 0.5f;
        const float drawH = voicesBackground.getHeight() * 0.5f;
        const float drawX = (getWidth() - drawW) * 0.5f;
        const float drawY = 380.0f + ((getHeight() - 380.0f) - drawH) * 0.5f;
        g.drawImage (voicesBackground,
                     juce::Rectangle<float> (drawX, drawY, drawW, drawH),
                     juce::RectanglePlacement::stretchToFit);
    }

    // Debug: 10px grid overlay
    g.setColour (juce::Colour (0x55FF0000));
    for (int x = 0; x < getWidth(); x += 10)
        g.drawVerticalLine (x, 0.0f, (float) getHeight());
    for (int y = 0; y < getHeight(); y += 10)
        g.drawHorizontalLine (y, 0.0f, (float) getWidth());
    // Darker lines every 50px
    g.setColour (juce::Colour (0xAAFF0000));
    for (int x = 0; x < getWidth(); x += 50)
        g.drawVerticalLine (x, 0.0f, (float) getHeight());
    for (int y = 0; y < getHeight(); y += 50)
        g.drawHorizontalLine (y, 0.0f, (float) getWidth());
    // Labels every 100px
    g.setColour (juce::Colour (0xDDFF0000));
    g.setFont (juce::FontOptions (9.0f));
    for (int x = 0; x < getWidth(); x += 100)
        g.drawText (juce::String (x), x + 1, 1, 40, 10, juce::Justification::left, false);
    for (int y = 10; y < getHeight(); y += 100)
        g.drawText (juce::String (y), 1, y + 1, 40, 10, juce::Justification::left, false);
}

void TTSS2AudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Version label — bottom strip
    versionLabel.setBounds (area.removeFromBottom (18).reduced (8, 0));

    // TTS controls — full width, top 380px (inside cloud)
    ttsControls.setBounds (0, 0, 600, 380);

    // Voice grid — full width, immediately below cloud
    voiceGrid.setBounds (0, 380, 600, voiceGrid.getTotalHeight());
}

void TTSS2AudioProcessorEditor::timerCallback()
{
    repaint (0, 0, getWidth(), 380);
    repaint (0, 380, getWidth(), getHeight() - 380);
}
