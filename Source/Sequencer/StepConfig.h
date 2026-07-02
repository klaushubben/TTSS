#pragma once
#include <juce_core/juce_core.h>

struct StepConfig
{
    bool enabled = true;
    juce::String phrase;
    juce::String voiceId;
    float rate = -1.0f;
    float pitch = -1.0f;
    float trimMs = -1.0f;
    int midiNote = 60;    // MIDI note that triggers this voice (0-127)
    bool retrigger = true; // true = restart on re-trigger, false = layer new voice
};

struct ClipKey
{
    juce::String phrase;
    juce::String voiceId;
    int rateMilli = 500;
    int pitchMilli = 1000;

    static ClipKey fromStepConfig (const StepConfig& step)
    {
        ClipKey key;
        key.phrase = step.phrase;
        key.voiceId = step.voiceId;
        key.rateMilli = juce::roundToInt (step.rate * 1000.0f);
        key.pitchMilli = juce::roundToInt (step.pitch * 1000.0f);
        return key;
    }

    bool operator== (const ClipKey& other) const
    {
        return phrase == other.phrase
            && voiceId == other.voiceId
            && rateMilli == other.rateMilli
            && pitchMilli == other.pitchMilli;
    }
};

struct ClipKeyHasher
{
    std::size_t operator() (const ClipKey& key) const noexcept
    {
        std::size_t h = 0;

        auto combine = [&h] (std::size_t v)
        {
            h ^= v + 0x9e3779b9 + (h << 6) + (h >> 2);
        };

        combine ((std::size_t) key.phrase.hashCode64());
        combine ((std::size_t) key.voiceId.hashCode64());
        combine ((std::size_t) key.rateMilli);
        combine ((std::size_t) key.pitchMilli);

        return h;
    }
};
