#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>
#include <unordered_map>
#include "../Sequencer/StepConfig.h"
#include "../TTS/TTSEngine.h"

struct AudioClip
{
    juce::AudioBuffer<float> mono;
    double sampleRate = 0.0;
};

using ClipHandle = std::shared_ptr<const AudioClip>;

class ClipRepository
{
public:
    explicit ClipRepository (TTSEngine& engine) : ttsEngine (engine) {}

    void clear();
    void setOutputSampleRate (double sampleRate);

    ClipHandle getOrEnqueue (const StepConfig& step);

    bool isPending (const StepConfig& step) const
    {
        if (step.phrase.isEmpty()) return false;
        const auto key = ClipKey::fromStepConfig (step);
        const juce::SpinLock::ScopedLockType lock (cacheLock);
        auto it = cache.find (key);
        return it != cache.end() && it->second.pending;
    }

private:
    struct Entry
    {
        ClipHandle clip;
        bool pending = false;
        std::uint64_t generation = 0;
        juce::String lastError;
    };

    void handleSynthesisComplete (const ClipKey& key,
                                  std::uint64_t generation,
                                  juce::AudioBuffer<float>&& buffer,
                                  double fromSampleRate);
    void handleSynthesisError (const ClipKey& key,
                               std::uint64_t generation,
                               const juce::String& message);
    static juce::AudioBuffer<float> resampleAndNormalize (juce::AudioBuffer<float>&& source,
                                                          double fromSampleRate,
                                                          double toSampleRate);

    TTSEngine& ttsEngine;
    mutable juce::SpinLock cacheLock;
    std::unordered_map<ClipKey, Entry, ClipKeyHasher> cache;
    std::atomic<double> outputSampleRate { 44100.0 };
    std::atomic<std::uint64_t> nextGeneration { 1 };
};
