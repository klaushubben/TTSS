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
    // Initialize all steps with defaults
    const char* defaultPhrases[] = { "one", "two", "three", "four", "five", "six", "seven", "eight" };
    for (int i = 0; i < maxSteps; ++i)
    {
        stepConfigs[(size_t) i].phrase = defaultPhrases[i];
        stepConfigs[(size_t) i].rate = 0.5f;
        stepConfigs[(size_t) i].pitch = 1.0f;
        stepConfigs[(size_t) i].volume = 1.0f;
        stepConfigs[(size_t) i].trimThreshold = 0.001f;
    }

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
    voices = voiceList;

    if (! voices.empty())
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        for (auto& step : stepConfigs)
        {
            if (step.voiceId.isEmpty())
                step.voiceId = voices.front().identifier;
        }
    }

    voicesReady.store (true);
    tryInitialSynthesis();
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

    if (newIndex == current)
        return;

    // Save current step's APVTS values before switching
    if (current >= 0)
        saveActiveToStep (current);

    selectedStepIndex.store (newIndex);

    // Load the new step's values into APVTS
    if (newIndex >= 0)
        loadStepToActive (newIndex);
}

void TTSS2AudioProcessor::saveActiveToStep (int stepIndex)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);

    juce::SpinLock::ScopedLockType lock (stepConfigLock);
    auto& step = stepConfigs[(size_t) clamped];
    step.rate = apvts.getRawParameterValue (ParamIDs::rate)->load();
    step.pitch = apvts.getRawParameterValue (ParamIDs::pitch)->load();
    step.volume = apvts.getRawParameterValue (ParamIDs::volume)->load();
    step.trimThreshold = apvts.getRawParameterValue (ParamIDs::trimThreshold)->load();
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
    setParameterPlainValue (apvts, ParamIDs::volume, step.volume);
    setParameterPlainValue (apvts, ParamIDs::trimThreshold, step.trimThreshold);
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

void TTSS2AudioProcessor::setStepVoiceId (int stepIndex, const juce::String& voiceId)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    {
        juce::SpinLock::ScopedLockType lock (stepConfigLock);
        stepConfigs[(size_t) clamped].voiceId = voiceId;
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

int TTSS2AudioProcessor::getCurrentStep() const
{
    return sequencer.getCurrentStep();
}

bool TTSS2AudioProcessor::isSequencerRunning() const
{
    return sequencer.isRunning();
}

int TTSS2AudioProcessor::getStepDivision (int stepIndex) const
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    return (int) apvts.getRawParameterValue (ParamIDs::stepDivision (clamped))->load();
}

void TTSS2AudioProcessor::setStepDivision (int stepIndex, int divisionIndex)
{
    const int clamped = juce::jlimit (0, maxSteps - 1, stepIndex);
    const int clampedDiv = juce::jlimit (0, 7, divisionIndex);
    auto* param = apvts.getParameter (ParamIDs::stepDivision (clamped));
    if (param != nullptr)
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 ((float) clampedDiv));
        param->endChangeGesture();
    }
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
    activeMidiNotes = 0;
    clipRepository.setOutputSampleRate (sampleRate);
    sequencer.prepare (sampleRate);
    sequencer.reset();
    sequencer.stop();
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
    activeMidiNotes = 0;
    sequencer.reset();
    sequencer.stop();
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

    // Read BPM from host
    double bpm = 120.0;
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (pos->getBpm())
                bpm = *pos->getBpm();
        }
    }

    // MIDI gate: first note-on starts sequencer, final note-off stops it.
    for (const auto metadata : midiMessages)
    {
        auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            ++activeMidiNotes;
            if (activeMidiNotes == 1)
            {
                sequencer.reset();
                sequencer.start();
            }
        }
        else if (msg.isNoteOff())
        {
            activeMidiNotes = juce::jmax (0, activeMidiNotes - 1);
            if (activeMidiNotes == 0)
                sequencer.stop();
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            activeMidiNotes = 0;
            sequencer.stop();
        }
    }
    midiMessages.clear();

    if (sequencer.isRunning())
    {
        int numSteps = (int) apvts.getRawParameterValue (ParamIDs::numSteps)->load();
        bool stepStates[maxSteps];
        for (int i = 0; i < maxSteps; ++i)
            stepStates[i] = apvts.getRawParameterValue (ParamIDs::stepEnabled (i))->load() > 0.5f;

        // Per-step divisions: 0=1/1, 1=1/2, 2=1/2t, 3=1/4, 4=1/4t, 5=1/8, 6=1/8t, 7=1/16
        const double divisions[] = { 4.0, 2.0, 4.0/3.0, 1.0, 2.0/3.0, 0.5, 1.0/3.0, 0.25 };
        double beatsPerStep[maxSteps];
        for (int i = 0; i < maxSteps; ++i)
        {
            int divIndex = (int) apvts.getRawParameterValue (ParamIDs::stepDivision (i))->load();
            beatsPerStep[i] = divisions[juce::jlimit (0, 7, divIndex)];
        }

        sequencer.processBlock (buffer.getNumSamples(), bpm, numSteps, beatsPerStep, stepStates,
            [&] (int stepIndex, int sampleOffset)
            {
                auto step = buildRuntimeStepConfig (stepIndex);
                auto clip = clipRepository.getOrEnqueue (step);
                if (clip != nullptr)
                    voicePool.trigger (std::move (clip), sampleOffset, step.volume);
            });
    }

    if (! sequencer.isRunning() && ! voicePool.hasActiveVoices())
        return;

    voicePool.renderBlock (buffer, buffer.getNumSamples());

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
            stepNode.setProperty ("volume", step.volume, nullptr);
            stepNode.setProperty ("trimThreshold", step.trimThreshold, nullptr);
            stepNode.setProperty ("enabled", step.enabled, nullptr);
            stepNode.setProperty ("stepDivision", (int) apvts.getRawParameterValue (ParamIDs::stepDivision (i))->load(), nullptr);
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
                step.volume = (float) stepNode.getProperty ("volume", 1.0f);
                step.trimThreshold = (float) stepNode.getProperty ("trimThreshold", 0.001f);
                step.enabled = (bool) stepNode.getProperty ("enabled", true);
                step.stepDivision = (int) stepNode.getProperty ("stepDivision", 3); // default 1/4

                // Restore per-step division APVTS param
                setParameterPlainValue (apvts, ParamIDs::stepDivision (index), (float) step.stepDivision);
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

    const int numSteps = (int) apvts.getRawParameterValue (ParamIDs::numSteps)->load();

    for (int stepIndex = 0; stepIndex < numSteps; ++stepIndex)
        clipRepository.getOrEnqueue (buildRuntimeStepConfig (stepIndex));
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

    if (step.voiceId.isEmpty() && ! voices.empty())
        step.voiceId = voices.front().identifier;

    // For the selected step, read live APVTS values
    if (clamped == selectedStepIndex.load())
    {
        step.rate = apvts.getRawParameterValue (ParamIDs::rate)->load();
        step.pitch = apvts.getRawParameterValue (ParamIDs::pitch)->load();
        step.volume = apvts.getRawParameterValue (ParamIDs::volume)->load();
        step.trimThreshold = apvts.getRawParameterValue (ParamIDs::trimThreshold)->load();
    }

    return step;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TTSS2AudioProcessor();
}
