#pragma once
#include <juce_dsp/juce_dsp.h>

class Limiter
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        limiter.prepare (spec);
        limiter.setThreshold (0.0f);
        limiter.setRelease (50.0f);
    }

    void reset()
    {
        limiter.reset();
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        juce::dsp::AudioBlock<float> block (buffer);
        juce::dsp::ProcessContextReplacing<float> context (block);
        limiter.process (context);
    }

private:
    juce::dsp::Limiter<float> limiter;
};
