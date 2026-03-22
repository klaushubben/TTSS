#pragma once
#include "TTSEngine.h"
#include <memory>

class AVSpeechTTSEngine : public TTSEngine
{
public:
    AVSpeechTTSEngine();
    ~AVSpeechTTSEngine() override;

    void enumerateVoicesAsync (VoicesReadyCallback callback) override;

    void synthesize (const juce::String& text,
                     const juce::String& voiceIdentifier,
                     float rate,
                     float pitch,
                     float volume,
                     float trimThreshold,
                     SynthesisCompleteCallback onComplete,
                     ErrorCallback onError) override;

    void cancelSynthesis() override;
    TTSState getState() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> pimpl;
};
