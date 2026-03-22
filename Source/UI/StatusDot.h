#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../TTS/TTSEngine.h"

class StatusDot : public juce::Component
{
public:
    void setState (TTSState state)
    {
        if (currentState != state)
        {
            currentState = state;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (2.0f);
        float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
        auto circle = juce::Rectangle<float> (size, size)
                          .withCentre (bounds.getCentre());

        juce::Colour colour;
        switch (currentState)
        {
            case TTSState::Idle:              colour = juce::Colours::grey; break;
            case TTSState::EnumeratingVoices: colour = juce::Colours::yellow; break;
            case TTSState::Synthesizing:      colour = juce::Colours::orange; break;
            case TTSState::Ready:             colour = juce::Colours::limegreen; break;
            case TTSState::Error:             colour = juce::Colours::red; break;
        }

        g.setColour (colour);
        g.fillEllipse (circle);

        g.setColour (colour.darker (0.3f));
        g.drawEllipse (circle, 1.0f);
    }

    juce::String getStateText() const
    {
        switch (currentState)
        {
            case TTSState::Idle:              return "Idle";
            case TTSState::EnumeratingVoices: return "Loading...";
            case TTSState::Synthesizing:      return "Synthesizing";
            case TTSState::Ready:             return "Ready";
            case TTSState::Error:             return "Error";
        }
        return {};
    }

private:
    TTSState currentState = TTSState::Idle;
};
