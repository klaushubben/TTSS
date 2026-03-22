#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
// Custom LookAndFeel for emoji-handle sliders in TTSS2 v2
// - Draws emoji text at the thumb position instead of a traditional thumb
// - Supports solid black tracks and split dashed/solid tracks (for trim slider)
// - No text boxes on sliders
//==============================================================================
class EmojiSliderLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::String emoji;
    bool flipEmoji = false;
    bool dashedLeftTrack = false;
    float emojiSize = 58.0f;
    float rotationDegrees = 0.0f;
    juce::Drawable* thumbDrawable = nullptr; // if set, draws this instead of emoji text

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                           const juce::Slider::SliderStyle, juce::Slider&) override
    {
        // --- Track ---
        float trackY = (float) y + (float) height * 0.5f;
        float trackH = 4.0f;
        float trackTop = trackY - trackH * 0.5f;

        if (dashedLeftTrack)
        {
            // Left of thumb: dashed grey (trimmed/silent)
            if (sliderPos > (float) x)
            {
                float dashLengths[] = { 6.0f, 4.0f };
                g.setColour (juce::Colour (0xFFd0d2d3));
                juce::Line<float> leftLine ((float) x, trackY, sliderPos, trackY);
                g.drawDashedLine (leftLine, dashLengths, 2, trackH);
            }

            // Right of thumb: solid black (playing)
            float rightStart = sliderPos;
            float rightEnd = (float) (x + width);
            if (rightEnd > rightStart)
            {
                g.setColour (juce::Colour (0xFF231f20));
                g.fillRect (rightStart, trackTop, rightEnd - rightStart, trackH);
            }
        }
        else
        {
            // Solid black track
            g.setColour (juce::Colour (0xFF231f20));
            g.fillRect ((float) x, trackTop, (float) width, trackH);
        }

        // --- Thumb ---
        float centreY = (float) y + (float) height * 0.5f;
        auto thumbBounds = juce::Rectangle<float> (emojiSize, emojiSize)
                               .withCentre ({ sliderPos, centreY });

        if (thumbDrawable != nullptr)
        {
            thumbDrawable->setTransformToFit (thumbBounds, juce::RectanglePlacement::centred);
            thumbDrawable->draw (g, 1.0f);
        }
        else if (emoji.isNotEmpty())
        {
            g.setFont (juce::FontOptions (emojiSize));

            juce::Graphics::ScopedSaveState save (g);
            juce::AffineTransform t;
            if (flipEmoji)
                t = juce::AffineTransform::scale (-1.0f, 1.0f, sliderPos, centreY);
            if (rotationDegrees != 0.0f)
                t = t.rotated (rotationDegrees * (juce::MathConstants<float>::pi / 180.0f),
                               sliderPos, centreY);
            g.addTransform (t);
            g.drawText (emoji, thumbBounds, juce::Justification::centred, false);
        }
    }

    // Hide the text box and inset slider range so emoji thumb isn't clipped at extents
    juce::Slider::SliderLayout getSliderLayout (juce::Slider& slider) override
    {
        auto layout = juce::LookAndFeel_V4::getSliderLayout (slider);
        layout.textBoxBounds = {};
        int pad = (int) (emojiSize * 0.5f);
        layout.sliderBounds = layout.sliderBounds.reduced (pad, 0);
        return layout;
    }

    juce::Label* createSliderTextBox (juce::Slider&) override
    {
        auto* label = new juce::Label();
        label->setVisible (false);
        return label;
    }
};

//==============================================================================
// Volume emoji thresholds
//==============================================================================
inline juce::String getVolumeEmoji (float normalised)
{
    float pct = normalised * 100.0f;
    if (pct <= 0.0f) return juce::String::fromUTF8 ("\xF0\x9F\x94\x87");      // U+1F507 🔇
    if (pct <= 33.0f) return juce::String::fromUTF8 ("\xF0\x9F\x94\x88");     // U+1F508 🔈
    if (pct <= 66.0f) return juce::String::fromUTF8 ("\xF0\x9F\x94\x89");     // U+1F509 🔉
    return juce::String::fromUTF8 ("\xF0\x9F\x94\x8A");                        // U+1F50A 🔊
}

//==============================================================================
// Rate emoji thresholds (with flip flags)
//==============================================================================
struct RateEmojiEntry
{
    float maxPct;
    const char* utf8;
    bool flip;
};

inline const RateEmojiEntry& getRateEmojiEntry (float normalised)
{
    static const RateEmojiEntry entries[] = {
        { 20.0f,  "\xF0\x9F\x90\x8C", false },  // U+1F40C 🐌 (already faces right)
        { 40.0f,  "\xF0\x9F\x90\xA2", true },   // U+1F422 🐢 (flip)
        { 60.0f,  "\xF0\x9F\xA6\x8E", false },  // U+1F98E 🦎 (already faces right)
        { 80.0f,  "\xF0\x9F\xA6\x8B", false },  // U+1F98B 🦋 (neutral)
        { 100.0f, "\xF0\x9F\x90\x9D", true },   // U+1F41D 🐝 (flip)
    };

    float pct = normalised * 100.0f;
    for (const auto& entry : entries)
        if (pct <= entry.maxPct)
            return entry;

    return entries[4];
}
