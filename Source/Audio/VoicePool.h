#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "ClipRepository.h"

class VoicePool
{
public:
    static constexpr int maxVoices = 32;

    void trigger (ClipHandle clip, int sampleOffset, float gain);
    void renderBlock (juce::AudioBuffer<float>& output, int numSamples);
    void reset();
    bool hasActiveVoices() const;

private:
    struct Voice
    {
        ClipHandle clip;
        int readPosition = 0;
        int startOffset = 0;
        float gain = 1.0f;
        bool active = false;
        int age = 0;
    };

    std::array<Voice, maxVoices> voices {};
    int ageCounter = 0;
};
