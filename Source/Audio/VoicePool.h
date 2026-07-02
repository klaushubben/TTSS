#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <array>
#include "ClipRepository.h"

class VoicePool
{
public:
    static constexpr int maxVoices = 32;

    void trigger (ClipHandle clip, int sampleOffset, float gain, int stepIndex, int trimSamples = 0);
    int triggerReturningSlot (ClipHandle clip, int sampleOffset, float gain, int stepIndex, int trimSamples = 0);
    void stopVoice (int slotIndex);
    void renderBlock (juce::AudioBuffer<float>& output, int numSamples, const float* perVoiceGains);
    void reset();
    bool hasActiveVoices() const;
    bool isSlotActiveForStep (int slotIndex, int stepIndex) const;
    uint32_t getActiveStepMask() const;

private:
    void rebuildActiveStepMask();

    struct Voice
    {
        ClipHandle clip;
        int readPosition = 0;
        int startOffset = 0;
        float gain = 1.0f;
        bool active = false;
        int age = 0;
        int stepIndex = -1;
    };

    std::array<Voice, maxVoices> voices {};
    int ageCounter = 0;
    std::atomic<uint32_t> activeStepMask { 0 };
};
