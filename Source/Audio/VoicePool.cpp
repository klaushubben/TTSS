#include "VoicePool.h"

void VoicePool::trigger (ClipHandle clip, int sampleOffset, float gain)
{
    if (clip == nullptr || clip->mono.getNumSamples() <= 0)
        return;

    // Find free voice, or steal oldest
    Voice* target = nullptr;
    int oldestAge = INT_MAX;

    for (auto& v : voices)
    {
        if (! v.active)
        {
            target = &v;
            break;
        }
        if (v.age < oldestAge)
        {
            oldestAge = v.age;
            target = &v;
        }
    }

    if (target != nullptr)
    {
        target->clip = std::move (clip);
        target->readPosition = 0;
        target->startOffset = sampleOffset;
        target->gain = gain;
        target->active = true;
        target->age = ++ageCounter;
    }
}

void VoicePool::renderBlock (juce::AudioBuffer<float>& output, int numSamples)
{
    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        if (v.clip == nullptr)
        {
            v.active = false;
            continue;
        }

        auto* src = v.clip->mono.getReadPointer (0);
        const int bufLen = v.clip->mono.getNumSamples();

        int start = v.startOffset;
        v.startOffset = 0; // only applies to first block

        for (int i = start; i < numSamples; ++i)
        {
            if (v.readPosition >= bufLen)
            {
                v.active = false;
                break;
            }

            for (int ch = 0; ch < output.getNumChannels(); ++ch)
                output.addSample (ch, i, src[v.readPosition] * v.gain);

            ++v.readPosition;
        }
    }
}

void VoicePool::reset()
{
    for (auto& v : voices)
    {
        v.active = false;
        v.clip.reset();
    }
    ageCounter = 0;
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
