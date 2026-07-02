#include "VoicePool.h"

void VoicePool::trigger (ClipHandle clip, int sampleOffset, float gain, int stepIndex, int trimSamples)
{
    triggerReturningSlot (std::move (clip), sampleOffset, gain, stepIndex, trimSamples);
}

int VoicePool::triggerReturningSlot (ClipHandle clip, int sampleOffset, float gain, int stepIndex, int trimSamples)
{
    if (clip == nullptr || clip->mono.getNumSamples() <= 0)
        return -1;

    // If trim offset exceeds clip length, skip playback entirely
    if (trimSamples >= clip->mono.getNumSamples())
        return -1;

    // Find free voice, or steal oldest
    int targetIndex = -1;
    int oldestAge = INT_MAX;

    for (int i = 0; i < maxVoices; ++i)
    {
        if (! voices[(size_t) i].active)
        {
            targetIndex = i;
            break;
        }
        if (voices[(size_t) i].age < oldestAge)
        {
            oldestAge = voices[(size_t) i].age;
            targetIndex = i;
        }
    }

    if (targetIndex >= 0)
    {
        auto& target = voices[(size_t) targetIndex];
        target.clip = std::move (clip);
        target.readPosition = trimSamples;
        target.startOffset = sampleOffset;
        target.gain = gain;
        target.stepIndex = stepIndex;
        target.active = true;
        target.age = ++ageCounter;
        rebuildActiveStepMask();
    }

    return targetIndex;
}

void VoicePool::stopVoice (int slotIndex)
{
    if (slotIndex >= 0 && slotIndex < maxVoices)
    {
        voices[(size_t) slotIndex].active = false;
        rebuildActiveStepMask();
    }
}

void VoicePool::renderBlock (juce::AudioBuffer<float>& output, int numSamples, const float* perVoiceGains)
{
    bool changed = false;

    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        if (v.clip == nullptr)
        {
            v.active = false;
            v.stepIndex = -1;
            changed = true;
            continue;
        }

        float effectiveGain = v.gain;
        if (perVoiceGains != nullptr && v.stepIndex >= 0 && v.stepIndex < maxVoices)
            effectiveGain *= perVoiceGains[v.stepIndex];

        auto* src = v.clip->mono.getReadPointer (0);
        const int bufLen = v.clip->mono.getNumSamples();

        int start = v.startOffset;
        v.startOffset = 0;

        for (int i = start; i < numSamples; ++i)
        {
            if (v.readPosition >= bufLen)
            {
                v.active = false;
                v.stepIndex = -1;
                changed = true;
                break;
            }

            for (int ch = 0; ch < output.getNumChannels(); ++ch)
                output.addSample (ch, i, src[v.readPosition] * effectiveGain);

            ++v.readPosition;
        }
    }

    if (changed)
        rebuildActiveStepMask();
}

void VoicePool::reset()
{
    for (auto& v : voices)
    {
        v.active = false;
        v.clip.reset();
        v.stepIndex = -1;
    }
    ageCounter = 0;
    activeStepMask.store (0);
}

bool VoicePool::hasActiveVoices() const
{
    for (const auto& v : voices)
    {
        if (v.active)
            return true;
    }
    return false;
}

bool VoicePool::isSlotActiveForStep (int slotIndex, int stepIndex) const
{
    if (slotIndex < 0 || slotIndex >= maxVoices)
        return false;

    const auto& voice = voices[(size_t) slotIndex];
    return voice.active && voice.stepIndex == stepIndex;
}

uint32_t VoicePool::getActiveStepMask() const
{
    return activeStepMask.load();
}

void VoicePool::rebuildActiveStepMask()
{
    uint32_t mask = 0;

    for (const auto& voice : voices)
    {
        if (! voice.active)
            continue;

        if (voice.stepIndex >= 0 && voice.stepIndex < 32)
            mask |= (1u << voice.stepIndex);
    }

    activeStepMask.store (mask);
}
