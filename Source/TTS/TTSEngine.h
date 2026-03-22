#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <functional>
#include <vector>

struct TTSVoiceInfo
{
    juce::String identifier;
    juce::String name;
    juce::String language;
};

enum class TTSState
{
    Idle,
    EnumeratingVoices,
    Synthesizing,
    Ready,
    Error
};

class TTSEngine
{
public:
    virtual ~TTSEngine() = default;

    using VoicesReadyCallback    = std::function<void (const std::vector<TTSVoiceInfo>&)>;
    using SynthesisCompleteCallback = std::function<void (juce::AudioBuffer<float>&&, double sampleRate)>;
    using ErrorCallback          = std::function<void (const juce::String& message)>;

    virtual void enumerateVoicesAsync (VoicesReadyCallback callback) = 0;

    virtual void synthesize (const juce::String& text,
                             const juce::String& voiceIdentifier,
                             float rate,
                             float pitch,
                             float volume,
                             float trimThreshold,
                             SynthesisCompleteCallback onComplete,
                             ErrorCallback onError) = 0;

    virtual void cancelSynthesis() = 0;
    virtual TTSState getState() const = 0;
};
