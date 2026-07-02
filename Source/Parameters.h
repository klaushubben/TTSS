#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

static constexpr int maxSteps = 8;

namespace ParamIDs
{
    inline constexpr const char* rate      = "rate";
    inline constexpr const char* pitch     = "pitch";
    inline constexpr const char* trimMs    = "trimMs";

    inline juce::String voiceVolume (int index)
    {
        return "voiceVolume_" + juce::String (index);
    }
    inline juce::String voiceMidiNote (int index)
    {
        return "voiceMidiNote_" + juce::String (index);
    }

    inline juce::String voiceRetrigger (int index)
    {
        return "voiceRetrigger_" + juce::String (index);
    }

    inline juce::String stepEnabled (int index)
    {
        return "stepEnabled_" + juce::String (index);
    }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::rate, 1 },
        "Rate",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        0.5f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::pitch, 1 },
        "Pitch",
        juce::NormalisableRange<float> (0.5f, 2.0f, 0.01f),
        1.0f));

    for (int i = 0; i < maxSteps; ++i)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ParamIDs::voiceVolume (i), 1 },
            "Voice " + juce::String (i + 1) + " Volume",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
            1.0f));
    }

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::trimMs, 1 },
        "Trim Ms",
        juce::NormalisableRange<float> (0.0f, 200.0f, 1.0f),
        50.0f));

    {
        static constexpr int defaultNotes[] = { 60, 62, 64, 65, 67, 69, 71, 72 };
        for (int i = 0; i < maxSteps; ++i)
        {
            params.push_back (std::make_unique<juce::AudioParameterInt> (
                juce::ParameterID { ParamIDs::voiceMidiNote (i), 1 },
                "Voice " + juce::String (i + 1) + " MIDI Note",
                0, 127, defaultNotes[i]));
        }
    }

    for (int i = 0; i < maxSteps; ++i)
    {
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { ParamIDs::voiceRetrigger (i), 1 },
            "Voice " + juce::String (i + 1) + " Retrigger",
            true));
    }

    for (int i = 0; i < maxSteps; ++i)
    {
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { ParamIDs::stepEnabled (i), 1 },
            "Step " + juce::String (i + 1),
            true));
    }

    return { params.begin(), params.end() };
}
