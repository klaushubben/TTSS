#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "TTS/TTSEngine.h"
#include "TTS/AVSpeechTTSEngine.h"
#include "Audio/ClipRepository.h"
#include "Audio/VoicePool.h"
#include "Audio/Limiter.h"
#include "Sequencer/StepConfig.h"
#include <array>

class TTSS2AudioProcessor : public juce::AudioProcessor
{
public:
    TTSS2AudioProcessor();
    ~TTSS2AudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Public API for editor
    juce::AudioProcessorValueTreeState apvts;

    TTSState getTTSState() const { return ttsEngine.getState(); }
    void triggerSynthesis();
    bool isStepRendering (int stepIndex) const;

    std::vector<TTSVoiceInfo> getVoices() const;
    bool areVoicesReady() const { return voicesReady.load(); }

    // Voice selection for per-voice editing
    int getSelectedStepIndex() const;
    void setSelectedStepIndex (int index);
    void addVoiceToSelection (int index);
    uint8_t getSelectedVoiceMask() const;
    bool isVoiceInGroup (int index) const;
    void syncGroupedVoices();

    // Per-step accessors
    juce::String getStepPhrase (int stepIndex) const;
    void setStepPhrase (int stepIndex, const juce::String& phrase);
    juce::String getStepVoiceId (int stepIndex) const;
    void setStepVoiceId (int stepIndex, const juce::String& voiceId);
    bool stepHasContent (int stepIndex) const;

    // Voice playback state (for UI)
    bool isVoicePlaying (int voiceIndex) const;
    uint32_t getActiveVoiceMask() const;
    int findVoiceForMidiNote (int midiNote) const;

    StepConfig getStepConfig (int stepIndex) const;
    void setStepConfig (int stepIndex, const StepConfig& config);

private:
    void onVoicesReady (const std::vector<TTSVoiceInfo>& voiceList);
    void tryInitialSynthesis();
    StepConfig buildRuntimeStepConfig (int stepIndex) const;
    void saveActiveToStep (int stepIndex);
    void loadStepToActive (int stepIndex);
    static void setParameterPlainValue (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, float plainValue);

    AVSpeechTTSEngine ttsEngine;
    ClipRepository clipRepository;
    VoicePool voicePool;
    Limiter limiter;

    mutable juce::SpinLock voicesLock;
    std::vector<TTSVoiceInfo> voices;
    std::atomic<bool> voicesReady { false };
    std::atomic<bool> prepared { false };
    std::atomic<bool> needsSynthesis { false };

    mutable juce::SpinLock stepConfigLock;
    std::array<StepConfig, maxSteps> stepConfigs;
    std::atomic<int> selectedStepIndex { 0 };
    std::atomic<uint8_t> selectedVoiceMask { 1 }; // bitmask of grouped voices

    std::array<int, maxSteps> activeVoiceSlot {};

    juce::String getDefaultVoiceId() const;

    double currentSampleRate = 44100.0;

    // Debounce timer for synthesis
    std::unique_ptr<juce::Timer> synthesisTimer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TTSS2AudioProcessor)
};
