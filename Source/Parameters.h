#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

static constexpr int maxSteps = 8;

namespace ParamIDs
{
    inline constexpr const char* voiceId   = "voiceId";
    inline constexpr const char* rate      = "rate";
    inline constexpr const char* pitch     = "pitch";
    inline constexpr const char* volume    = "volume";
    inline constexpr const char* trimThreshold = "trimThreshold";
    inline constexpr const char* numSteps  = "numSteps";
    inline juce::String stepDivision (int step)
    {
        return "stepDivision_" + juce::String (step);
    }

    inline juce::String stepEnabled (int index)
    {
        return "stepEnabled_" + juce::String (index);
    }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ParamIDs::voiceId, 1 },
        "Voice",
        juce::StringArray { "Default" },
        0));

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

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::volume, 1 },
        "Volume",
        juce::NormalisableRange<float> (0.0f, 1.0f, 0.01f),
        1.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ParamIDs::trimThreshold, 1 },
        "Trim Threshold",
        juce::NormalisableRange<float> (0.0001f, 0.01f, 0.0001f),
        0.001f));

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { ParamIDs::numSteps, 1 },
        "Steps",
        1, maxSteps, 4));

    for (int i = 0; i < maxSteps; ++i)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { ParamIDs::stepDivision (i), 1 },
            "Step " + juce::String (i + 1) + " Length",
            juce::StringArray { "1/1", "1/2", "1/2t", "1/4", "1/4t", "1/8", "1/8t", "1/16" },
            3)); // default 1/4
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
