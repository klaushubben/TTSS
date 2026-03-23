#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>

class StepSequencer
{
public:
    using StepTriggerCallback = std::function<void (int stepIndex, int sampleOffset)>;

    void prepare (double sampleRate)
    {
        currentSampleRate = sampleRate;
    }

    void reset()
    {
        sampleCounter = 0.0;
        currentStep = 0;
    }

    void start()
    {
        running = true;
    }

    void stop()
    {
        running = false;
    }

    bool isRunning() const { return running; }
    int getCurrentStep() const { return currentStep; }

    void processBlock (int numSamples, double bpm, int numSteps,
                       const double* beatsPerStep,
                       const bool* stepEnabled,
                       StepTriggerCallback onTrigger);

private:
    double currentSampleRate = 44100.0;
    double sampleCounter = 0.0;
    int currentStep = 0;
    bool running = false;
};
