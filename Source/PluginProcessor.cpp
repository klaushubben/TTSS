#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_utils/juce_audio_utils.h>

class SynthesisDebounceTimer : public juce::Timer
{
public:
    SynthesisDebounceTimer (TTSS2AudioProcessor& p) : processor (p) {}

    void timerCallback() override
    {
        stopTimer();
        processor.triggerSynthesis();
    }

private:
    TTSS2AudioProcessor& processor;
};

TTSS2AudioProcessor::TTSS2AudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createParameterLayout()),
      clipRepository (ttsEngine)
{
    // Initialize all voices with defaults
    const char* defaultPhrases[] = { "one", "two", "three", "four", "five", "six", "seven", "eight" };
    for (int i = 0; i < maxSteps; ++i)
    {
        stepConfigs[(size_t) i].phrase = defaultPhrases[i];
        stepConfigs[(size_t) i].rate = 0.5f;
        stepConfigs[(size_t) i].pitch = 1.0f;
        stepConfigs[(size_t) i].trimMs = 50.0f;
        static const int defaultNotes[] = { 60, 62, 64, 65, 67, 69, 71, 72 };
        stepConfigs[(size_t) i].midiNote = defaultNotes[i];
        stepConfigs[(size_t) i].retrigger = true;
    }
    activeVoiceSlot.fill (-1);

    synthesisTimer = std::make_unique<SynthesisDebounceTimer> (*this);

    // Kick off voice enumeration — dispatch result to message thread
    ttsEngine.enumerateVoicesAsync ([this] (const std::vector<TTSVoiceInfo>& voiceList)
    {
        auto voicesCopy = voiceList;
        juce::MessageManager::callAsync ([this, v = std::move (voicesCopy)]()
        {
            onVoicesReady (v);
        });
    });
}

TTSS2AudioProcessor::~TTSS2AudioProcessor()
{
    synthesisTimer->stopTimer();
    ttsEngine.cancelSynthesis();
}

void TTSS2AudioProcessor::setParameterPlainValue (juce::AudioProcessorValueTreeState& state,
                                                  const juce::String& paramId,
                                                  float plainValue)
{
    if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (paramId)))
    {
        const float normalized = parameter->convertTo0to1 (plainValue);
        parameter->setValueNotifyingHost (normalized);
    }
}

void TTSS2AudioProcessor::onVoicesReady (const std::vector<TTSVoiceInfo>& voiceList)
{
    {
        juce::SpinLock::ScopedLockType voiceLock (voicesLock);
        voices = voiceList;
    }

    const auto defaultVoiceId = getDefaultVoiceId();
    if (defaultVoiceId.isNotEmpty())
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        for (auto& step : stepConfigs)
        {
            if (step.voiceId.isEmpty())
                step.voiceId = defaultVoiceId;
        }
    }

    voicesReady.store (true);
    tryInitialSynthesis();
}

std::vector<TTSVoiceInfo> TTSS2AudioProcessor::getVoices() const
{
    juce::SpinLock::ScopedLockType lock (voicesLock);
    return voices;
}

int TTSS2AudioProcessor::getSelectedStepIndex() const
{
    return selectedStepIndex.load();
}

void TTSS2AudioProcessor::setSelectedStepIndex (int index)
{
    // Allow -1 for "no selection" (playback mode)
    const int newIndex = (index < 0) ? -1 : juce::jlimit (0, maxSteps - 1, index);
    const int current = selectedStepIndex.load();

    // Save current APVTS values to all grouped voices before switching
    if (current >= 0)
        syncGroupedVoices();

    selectedStepIndex.store (newIndex);
    selectedVoiceMask.store (newIndex >= 0 ? (uint8_t) (1 << newIndex) : 0);

    // Load the new voice's values into APVTS
    if (newIndex >= 0)
        loadStepToActive (newIndex);
}

void TTSS2AudioProcessor::addVoiceToSelection (int index)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, index);
    const int primary = selectedStepIndex.load();

    if (primary < 0)
    {
        // No current selection — treat as single select
        setSelectedStepIndex (clamped);
        return;
    }

    // Save current APVTS to all grouped voices first
    syncGroupedVoices();

    // Add new voice to the mask
    selectedVoiceMask.fetch_or (static_cast<uint8_t> (1 << clamped));
}

uint8_t TTSS2AudioProcessor::getSelectedVoiceMask() const
{
    return selectedVoiceMask.load();
}

bool TTSS2AudioProcessor::isVoiceInGroup (int index) const
{
    if (index < 0 || index >= maxSteps)
        return false;
    return (selectedVoiceMask.load() & (1 << index)) != 0;
}

void TTSS2AudioProcessor::syncGroupedVoices()
{
    const int primary = selectedStepIndex.load();
    if (primary < 0)
        return;

    // Read live APVTS values
    float rate = apvts.getRawParameterValue (ParamIDs::rate)->load();
    float pitch = apvts.getRawParameterValue (ParamIDs::pitch)->load();
    float trimMs = apvts.getRawParameterValue (ParamIDs::trimMs)->load();

    uint8_t mask = selectedVoiceMask.load();

    juce::SpinLock::ScopedLockType lock (stepConfigLock);
    for (int i = 0; i < maxSteps; ++i)
    {
        if ((mask & (1 << i)) != 0)
        {
            auto& step = stepConfigs[(size_t) i];
            step.rate = rate;
            step.pitch = pitch;
            step.trimMs = trimMs;
            step.enabled = apvts.getRawParameterValue (ParamIDs::stepEnabled (i))->load() > 0.5f;
            // Phrase is NOT synced — stays individual per voice
        }
    }
}

void TTSS2AudioProcessor::saveActiveToStep (int stepIndex)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);

    juce::SpinLock::ScopedLockType lock (stepConfigLock);
    auto& step = stepConfigs[(size_t) clamped];
    step.rate = apvts.getRawParameterValue (ParamIDs::rate)->load();
    step.pitch = apvts.getRawParameterValue (ParamIDs::pitch)->load();
    step.trimMs = apvts.getRawParameterValue (ParamIDs::trimMs)->load();
    step.enabled = apvts.getRawParameterValue (ParamIDs::stepEnabled (clamped))->load() > 0.5f;
}

void TTSS2AudioProcessor::loadStepToActive (int stepIndex)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);

    StepConfig step;
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        step = stepConfigs[(size_t) clamped];
    }

    setParameterPlainValue (apvts, ParamIDs::rate, step.rate);
    setParameterPlainValue (apvts, ParamIDs::pitch, step.pitch);
    setParameterPlainValue (apvts, ParamIDs::trimMs, step.trimMs);
}

juce::String TTSS2AudioProcessor::getStepPhrase (int stepIndex) const
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    juce::SpinLock::ScopedLockType lock (stepConfigLock);
    return stepConfigs[(size_t) clamped].phrase;
}

void TTSS2AudioProcessor::setStepPhrase (int stepIndex, const juce::String& phrase)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        stepConfigs[(size_t) clamped].phrase = phrase;
    }

    // Debounce synthesis
    synthesisTimer->stopTimer();
    synthesisTimer->startTimer (300);
}

juce::String TTSS2AudioProcessor::getStepVoiceId (int stepIndex) const
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    juce::SpinLock::ScopedLockType lock (stepConfigLock);
    return stepConfigs[(size_t) clamped].voiceId;
}

void TTSS2AudioProcessor::setStepVoiceId (int /*stepIndex*/, const juce::String& voiceId)
{
    uint8_t mask = selectedVoiceMask.load();
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        // Apply to all grouped voices
        for (int i = 0; i < maxSteps; ++i)
        {
            if ((mask & (1 << i)) != 0)
                stepConfigs[(size_t) i].voiceId = voiceId;
        }
    }

    triggerSynthesis();
}

bool TTSS2AudioProcessor::stepHasContent (int stepIndex) const
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    juce::SpinLock::ScopedLockType lock (stepConfigLock);
    const auto& step = stepConfigs[(size_t) clamped];
    static const juce::StringArray defaults { "one", "two", "three", "four", "five", "six", "seven", "eight", "Hello world" };
    return step.phrase.isNotEmpty() && ! defaults.contains (step.phrase);
}

bool TTSS2AudioProcessor::isVoicePlaying (int voiceIndex) const
{
    if (voiceIndex < 0 || voiceIndex >= maxSteps)
        return false;

    return (voicePool.getActiveStepMask() & (1u << voiceIndex)) != 0;
}

uint32_t TTSS2AudioProcessor::getActiveVoiceMask() const
{
    return voicePool.getActiveStepMask();
}

int TTSS2AudioProcessor::findVoiceForMidiNote (int midiNote) const
{
    for (int i = 0; i < maxSteps; ++i)
    {
        int assignedNote = (int) apvts.getRawParameterValue (ParamIDs::voiceMidiNote (i))->load();
        if (assignedNote == midiNote)
            return i;
    }
    return -1;
}

void TTSS2AudioProcessor::tryInitialSynthesis()
{
    if (voicesReady.load() && prepared.load())
    {
        if (needsSynthesis.exchange (false))
            triggerSynthesis();
        else
            triggerSynthesis();
    }
}

void TTSS2AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    activeVoiceSlot.fill (-1);
    clipRepository.setOutputSampleRate (sampleRate);
    voicePool.reset();

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels = (juce::uint32) getTotalNumOutputChannels();
    limiter.prepare (spec);

    prepared.store (true);
    tryInitialSynthesis();
}

void TTSS2AudioProcessor::releaseResources()
{
    activeVoiceSlot.fill (-1);
    voicePool.reset();
    clipRepository.clear();
    limiter.reset();
}

bool TTSS2AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOutput = layouts.getMainOutputChannelSet();
    return mainOutput == juce::AudioChannelSet::mono()
        || mainOutput == juce::AudioChannelSet::stereo();
}

void TTSS2AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    // Process MIDI messages — each voice triggered by its assigned MIDI note
    for (const auto metadata : midiMessages)
    {
        auto msg = metadata.getMessage();
        int sampleOffset = metadata.samplePosition;

        if (msg.isNoteOn())
        {
            int voiceIdx = findVoiceForMidiNote (msg.getNoteNumber());
            if (voiceIdx >= 0)
            {
                bool enabled = apvts.getRawParameterValue (
                    ParamIDs::stepEnabled (voiceIdx))->load() > 0.5f;
                if (! enabled)
                    continue;

                auto config = buildRuntimeStepConfig (voiceIdx);
                auto clip = clipRepository.getOrEnqueue (config);
                if (clip != nullptr)
                {
                    int trimSamples = (int) (config.trimMs * 0.001f * (float) getSampleRate());
                    bool retrig = apvts.getRawParameterValue (
                        ParamIDs::voiceRetrigger (voiceIdx))->load() > 0.5f;

                    if (retrig)
                    {
                        int oldSlot = activeVoiceSlot[(size_t) voiceIdx];
                        if (voicePool.isSlotActiveForStep (oldSlot, voiceIdx))
                            voicePool.stopVoice (oldSlot);

                        activeVoiceSlot[(size_t) voiceIdx] =
                            voicePool.triggerReturningSlot (std::move (clip), sampleOffset, 1.0f, voiceIdx, trimSamples);
                    }
                    else
                    {
                        voicePool.trigger (std::move (clip), sampleOffset, 1.0f, voiceIdx, trimSamples);
                    }
                }
            }
        }
        else if (msg.isNoteOff())
        {
            juce::ignoreUnused (msg);
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            voicePool.reset();
            activeVoiceSlot.fill (-1);
        }
        else if (msg.isController())
        {
            int cc = msg.getControllerNumber();
            int val = msg.getControllerValue();
            // CC 80-87 = mute toggle for voices 0-7
            if (cc >= 80 && cc <= 87)
            {
                int voiceIdx = cc - 80;
                auto* param = apvts.getParameter (ParamIDs::stepEnabled (voiceIdx));
                if (param != nullptr)
                    param->setValueNotifyingHost ((val >= 64) ? 1.0f : 0.0f);
            }
        }
    }
    midiMessages.clear();

    if (! voicePool.hasActiveVoices())
        return;

    float voiceGains[maxSteps];
    for (int i = 0; i < maxSteps; ++i)
        voiceGains[i] = apvts.getRawParameterValue (ParamIDs::voiceVolume (i))->load();

    voicePool.renderBlock (buffer, buffer.getNumSamples(), voiceGains);
    limiter.process (buffer);
}

juce::AudioProcessorEditor* TTSS2AudioProcessor::createEditor()
{
    return new TTSS2AudioProcessorEditor (*this);
}

void TTSS2AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const int selIdx = selectedStepIndex.load();
    if (selIdx >= 0)
        saveActiveToStep (selIdx);
    auto state = apvts.copyState();

    state.setProperty ("selectedStepIndex", selIdx, nullptr);

    state.removeChild (state.getChildWithName ("Steps"), nullptr);
    juce::ValueTree stepsTree ("Steps");
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        for (int i = 0; i < maxSteps; ++i)
        {
            const auto& step = stepConfigs[(size_t) i];
            juce::ValueTree stepNode ("Step");
            stepNode.setProperty ("index", i, nullptr);
            stepNode.setProperty ("phrase", step.phrase, nullptr);
            stepNode.setProperty ("voiceId", step.voiceId, nullptr);
            stepNode.setProperty ("rate", step.rate, nullptr);
            stepNode.setProperty ("pitch", step.pitch, nullptr);
            stepNode.setProperty ("trimMs", step.trimMs, nullptr);
            stepNode.setProperty ("enabled", step.enabled, nullptr);
            stepNode.setProperty ("midiNote", step.midiNote, nullptr);
            stepNode.setProperty ("retrigger", step.retrigger, nullptr);
            stepsTree.addChild (stepNode, -1, nullptr);
        }
    }
    state.addChild (stepsTree, -1, nullptr);

    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void TTSS2AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));

    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));

        if (auto stepsTree = apvts.state.getChildWithName ("Steps"); stepsTree.isValid())
        {
            juce::SpinLock::ScopedLockType lock (stepConfigLock);
            for (int i = 0; i < stepsTree.getNumChildren(); ++i)
            {
                auto stepNode = stepsTree.getChild (i);
                if (! stepNode.hasType ("Step"))
                    continue;

                const int index = juce::jlimit (0, maxSteps - 1, (int) stepNode.getProperty ("index", i));
                auto& step = stepConfigs[(size_t) index];
                step.phrase = stepNode.getProperty ("phrase", "Hello world").toString();
                step.voiceId = stepNode.getProperty ("voiceId", "").toString();
                step.rate = (float) stepNode.getProperty ("rate", 0.5f);
                step.pitch = (float) stepNode.getProperty ("pitch", 1.0f);
                step.trimMs = (float) stepNode.getProperty ("trimMs", 50.0f);
                step.enabled = (bool) stepNode.getProperty ("enabled", true);
                static const int defaultNotes[] = { 60, 62, 64, 65, 67, 69, 71, 72 };
                step.midiNote = (int) stepNode.getProperty ("midiNote", defaultNotes[index]);
                step.retrigger = (bool) stepNode.getProperty ("retrigger", true);

                // Restore per-voice APVTS params
                setParameterPlainValue (apvts, ParamIDs::voiceMidiNote (index), (float) step.midiNote);
                if (auto* retrigParam = apvts.getParameter (ParamIDs::voiceRetrigger (index)))
                    retrigParam->setValueNotifyingHost (step.retrigger ? 1.0f : 0.0f);
            }
        }

        selectedStepIndex.store (juce::jlimit (0, maxSteps - 1,
            (int) apvts.state.getProperty ("selectedStepIndex", 0)));
        loadStepToActive (selectedStepIndex.load());

        needsSynthesis.store (true);
        tryInitialSynthesis();
    }
}

void TTSS2AudioProcessor::triggerSynthesis()
{
    if (! voicesReady.load())
        return;

    const int selForSynth = selectedStepIndex.load();
    if (selForSynth >= 0)
        saveActiveToStep (selForSynth);

    for (int voiceIndex = 0; voiceIndex < maxSteps; ++voiceIndex)
        clipRepository.getOrEnqueue (buildRuntimeStepConfig (voiceIndex));
}

bool TTSS2AudioProcessor::isStepRendering (int stepIndex) const
{
    return clipRepository.isPending (buildRuntimeStepConfig (stepIndex));
}

StepConfig TTSS2AudioProcessor::getStepConfig (int stepIndex) const
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    juce::SpinLock::ScopedLockType lock (stepConfigLock);
    return stepConfigs[(size_t) clamped];
}

void TTSS2AudioProcessor::setStepConfig (int stepIndex, const StepConfig& config)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        stepConfigs[(size_t) clamped] = config;
    }

    clipRepository.getOrEnqueue (buildRuntimeStepConfig (clamped));
}

StepConfig TTSS2AudioProcessor::buildRuntimeStepConfig (int stepIndex) const
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);

    StepConfig step;
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        step = stepConfigs[(size_t) clamped];
    }

    step.enabled = apvts.getRawParameterValue (ParamIDs::stepEnabled (clamped))->load() > 0.5f;
    step.midiNote = (int) apvts.getRawParameterValue (ParamIDs::voiceMidiNote (clamped))->load();
    step.retrigger = apvts.getRawParameterValue (ParamIDs::voiceRetrigger (clamped))->load() > 0.5f;

    if (step.voiceId.isEmpty())
        step.voiceId = getDefaultVoiceId();

    // For the selected step, read live APVTS values
    if (clamped == selectedStepIndex.load())
    {
        step.rate = apvts.getRawParameterValue (ParamIDs::rate)->load();
        step.pitch = apvts.getRawParameterValue (ParamIDs::pitch)->load();
        step.trimMs = apvts.getRawParameterValue (ParamIDs::trimMs)->load();
    }

    return step;
}

juce::String TTSS2AudioProcessor::getDefaultVoiceId() const
{
    juce::SpinLock::ScopedLockType lock (voicesLock);
    return voices.empty() ? juce::String() : voices.front().identifier;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TTSS2AudioProcessor();
}
