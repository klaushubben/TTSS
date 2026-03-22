#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

class AudioBufferStore
{
public:
    void store (juce::AudioBuffer<float>&& buffer, double sampleRate)
    {
        juce::SpinLock::ScopedLockType lock (spinLock);
        storedBuffer = std::move (buffer);
        storedSampleRate = sampleRate;
    }

    // For audio thread — returns nullptr if lock not acquired
    const juce::AudioBuffer<float>* tryRead (double& outSampleRate) const
    {
        if (spinLock.tryEnter())
        {
            if (storedBuffer.getNumSamples() > 0)
            {
                outSampleRate = storedSampleRate;
                spinLock.exit();
                return &storedBuffer;
            }
            spinLock.exit();
        }
        return nullptr;
    }

    // Non-realtime read
    const juce::AudioBuffer<float>& getBuffer() const { return storedBuffer; }
    double getSampleRate() const { return storedSampleRate; }
    bool hasBuffer() const { return storedBuffer.getNumSamples() > 0; }

private:
    mutable juce::SpinLock spinLock;
    juce::AudioBuffer<float> storedBuffer;
    double storedSampleRate = 0.0;
};
