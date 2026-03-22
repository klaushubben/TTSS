#include "ClipRepository.h"

void ClipRepository::clear()
{
    const juce::SpinLock::ScopedLockType lock (cacheLock);
    cache.clear();
}

void ClipRepository::setOutputSampleRate (double sampleRate)
{
    outputSampleRate.store (sampleRate);
}

ClipHandle ClipRepository::getOrEnqueue (const StepConfig& step)
{
    if (! step.enabled || step.phrase.isEmpty())
        return {};

    const auto key = ClipKey::fromStepConfig (step);
    std::uint64_t generation = 0;
    bool enqueue = false;

    {
        const juce::SpinLock::ScopedLockType lock (cacheLock);
        auto& entry = cache[key];

        if (entry.clip != nullptr)
            return entry.clip;

        if (! entry.pending)
        {
            entry.pending = true;
            entry.lastError = {};
            generation = nextGeneration.fetch_add (1);
            entry.generation = generation;
            enqueue = true;
        }
    }

    if (! enqueue)
        return {};

    const float rate = juce::jlimit (0.0f, 1.0f, step.rate);
    const float pitch = juce::jlimit (0.5f, 2.0f, step.pitch);
    const float trimThreshold = juce::jlimit (0.0001f, 0.01f, step.trimThreshold);

    ttsEngine.synthesize (step.phrase,
                          step.voiceId,
                          rate,
                          pitch,
                          1.0f,
                          trimThreshold,
                          [this, key, generation] (juce::AudioBuffer<float>&& buffer, double fromSampleRate)
                          {
                              handleSynthesisComplete (key, generation, std::move (buffer), fromSampleRate);
                          },
                          [this, key, generation] (const juce::String& message)
                          {
                              handleSynthesisError (key, generation, message);
                          });

    return {};
}

void ClipRepository::handleSynthesisComplete (const ClipKey& key,
                                              std::uint64_t generation,
                                              juce::AudioBuffer<float>&& buffer,
                                              double fromSampleRate)
{
    auto clip = std::make_shared<AudioClip>();
    clip->sampleRate = outputSampleRate.load();
    clip->mono = resampleAndNormalize (std::move (buffer), fromSampleRate, clip->sampleRate);

    const juce::SpinLock::ScopedLockType lock (cacheLock);
    auto it = cache.find (key);
    if (it == cache.end())
        return;

    auto& entry = it->second;
    if (entry.generation != generation)
        return;

    entry.pending = false;
    entry.lastError = {};
    entry.clip = clip;
}

void ClipRepository::handleSynthesisError (const ClipKey& key,
                                           std::uint64_t generation,
                                           const juce::String& message)
{
    const juce::SpinLock::ScopedLockType lock (cacheLock);
    auto it = cache.find (key);
    if (it == cache.end())
        return;

    auto& entry = it->second;
    if (entry.generation != generation)
        return;

    entry.pending = false;
    entry.lastError = message;
}

juce::AudioBuffer<float> ClipRepository::resampleAndNormalize (juce::AudioBuffer<float>&& source,
                                                               double fromSampleRate,
                                                               double toSampleRate)
{
    if (source.getNumSamples() <= 0)
        return {};

    if (std::abs (fromSampleRate - toSampleRate) < 1.0)
    {
        float peak = source.getMagnitude (0, source.getNumSamples());
        if (peak > 0.0f)
            source.applyGain (1.0f / peak);
        return std::move (source);
    }

    const double ratio = fromSampleRate / toSampleRate;
    const int newLength = (int) std::ceil ((double) source.getNumSamples() / ratio);

    juce::AudioBuffer<float> resampled (1, newLength);
    juce::LagrangeInterpolator interpolator;
    interpolator.reset();

    // process() returns number of INPUT samples consumed, not output samples.
    // The output buffer is fully written with newLength samples.
    const int inputUsed = interpolator.process (ratio,
                                                source.getReadPointer (0),
                                                resampled.getWritePointer (0),
                                                newLength);
    juce::ignoreUnused (inputUsed);

    if (resampled.getNumSamples() > 0)
    {
        const float peak = resampled.getMagnitude (0, resampled.getNumSamples());
        if (peak > 0.0f)
            resampled.applyGain (1.0f / peak);
    }

    return resampled;
}
