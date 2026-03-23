#include "StepSequencer.h"

void StepSequencer::processBlock (int numSamples, double bpm, int numSteps,
                                   const double* beatsPerStep,
                                   const bool* stepEnabled,
                                   StepTriggerCallback onTrigger)
{
    if (! running || bpm <= 0.0 || numSteps <= 0)
        return;

    double samplesPerStep = (60.0 / bpm) * beatsPerStep[currentStep] * currentSampleRate;

    for (int i = 0; i < numSamples; ++i)
    {
        if (sampleCounter >= samplesPerStep)
        {
            sampleCounter -= samplesPerStep;
            currentStep = (currentStep + 1) % numSteps;
            samplesPerStep = (60.0 / bpm) * beatsPerStep[currentStep] * currentSampleRate;
        }

        if (sampleCounter < 1.0) // trigger at start of step
        {
            if (stepEnabled[currentStep] && onTrigger)
                onTrigger (currentStep, i);
        }

        sampleCounter += 1.0;
    }
}
