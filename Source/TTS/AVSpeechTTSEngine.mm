#include "AVSpeechTTSEngine.h"
#import <AVFoundation/AVFoundation.h>
#include <deque>

struct AVSpeechTTSEngine::Impl
{
    std::atomic<TTSState> state { TTSState::Idle };
    std::unique_ptr<juce::Thread> workerThread;
    std::atomic<uint64_t> cancelGeneration { 0 };
    juce::SpinLock synthesizerLock;
    AVSpeechSynthesizer* currentSynthesizer = nil;

    class WorkerThread : public juce::Thread
    {
    public:
        using Task = std::function<void()>;

        WorkerThread() : juce::Thread ("TTS Worker") {}

        void enqueue (Task task)
        {
            {
                juce::SpinLock::ScopedLockType lock (taskLock);
                taskQueue.push_back (std::move (task));
            }
            notify();
        }

        void run() override
        {
            while (! threadShouldExit())
            {
                Task task;
                {
                    juce::SpinLock::ScopedLockType lock (taskLock);
                    if (! taskQueue.empty())
                    {
                        task = std::move (taskQueue.front());
                        taskQueue.pop_front();
                    }
                }

                if (task)
                    task();
                else
                    wait (-1);
            }
        }

        void clearQueue()
        {
            juce::SpinLock::ScopedLockType lock (taskLock);
            taskQueue.clear();
        }

    private:
        juce::SpinLock taskLock;
        std::deque<Task> taskQueue;
    };

    WorkerThread worker;

    Impl()
    {
        worker.startThread (juce::Thread::Priority::normal);
    }

    ~Impl()
    {
        worker.stopThread (5000);
    }
};

AVSpeechTTSEngine::AVSpeechTTSEngine()
    : pimpl (std::make_unique<Impl>())
{
}

AVSpeechTTSEngine::~AVSpeechTTSEngine() = default;

void AVSpeechTTSEngine::enumerateVoicesAsync (VoicesReadyCallback callback)
{
    pimpl->state.store (TTSState::EnumeratingVoices);

    pimpl->worker.enqueue ([this, cb = std::move (callback)]()
    {
        @autoreleasepool
        {
            std::vector<TTSVoiceInfo> voices;
            NSArray<AVSpeechSynthesisVoice*>* systemVoices = [AVSpeechSynthesisVoice speechVoices];

            for (AVSpeechSynthesisVoice* v in systemVoices)
            {
                // Filter to English voices for simplicity
                if ([v.language hasPrefix:@"en"])
                {
                    TTSVoiceInfo info;
                    info.identifier = juce::String ([v.identifier UTF8String]);
                    info.name       = juce::String ([v.name UTF8String]);
                    info.language   = juce::String ([v.language UTF8String]);
                    voices.push_back (std::move (info));
                }
            }

            // Sort by name
            std::sort (voices.begin(), voices.end(),
                       [] (const auto& a, const auto& b) { return a.name < b.name; });

            pimpl->state.store (TTSState::Idle);

            if (cb)
                cb (voices);
        }
    });
}

void AVSpeechTTSEngine::synthesize (const juce::String& text,
                                     const juce::String& voiceIdentifier,
                                     float rate,
                                     float pitch,
                                     float volume,
                                     SynthesisCompleteCallback onComplete,
                                     ErrorCallback onError)
{
    if (text.isEmpty())
    {
        if (onError)
            onError ("Text is empty");
        return;
    }

    pimpl->state.store (TTSState::Synthesizing);

    pimpl->worker.enqueue ([this,
                            textCopy = text,
                            voiceId = voiceIdentifier,
                            r = rate, p = pitch, v = volume,
                            requestGeneration = pimpl->cancelGeneration.load(),
                            complete = std::move (onComplete),
                            error = std::move (onError)]()
    {
        @autoreleasepool
        {
            if (requestGeneration != pimpl->cancelGeneration.load())
                return;

            NSString* nsText = [NSString stringWithUTF8String: textCopy.toRawUTF8()];
            if (nsText == nil)
                nsText = @"";
            AVSpeechUtterance* utterance = [[AVSpeechUtterance alloc] initWithString: nsText];

            // Set voice
            if (voiceId.isNotEmpty())
            {
                NSString* nsVoiceId = [NSString stringWithUTF8String: voiceId.toRawUTF8()];
                AVSpeechSynthesisVoice* voice = (nsVoiceId != nil)
                    ? [AVSpeechSynthesisVoice voiceWithIdentifier: nsVoiceId]
                    : nil;
                if (voice != nil)
                    utterance.voice = voice;
            }

            // Map rate: our 0-1 → AVSpeech range
            // AVSpeechUtteranceDefaultSpeechRate is ~0.5, min is 0, max is 1
            utterance.rate = AVSpeechUtteranceMinimumSpeechRate
                + r * (AVSpeechUtteranceMaximumSpeechRate - AVSpeechUtteranceMinimumSpeechRate);
            utterance.pitchMultiplier = p;
            utterance.volume = v;

            AVSpeechSynthesizer* synthesizer = [[AVSpeechSynthesizer alloc] init];
            {
                juce::SpinLock::ScopedLockType lock (pimpl->synthesizerLock);
                if (requestGeneration != pimpl->cancelGeneration.load())
                    return;
                pimpl->currentSynthesizer = synthesizer;
            }

            __block std::vector<float> collectedSamples;
            __block double nativeSampleRate = 0.0;
            // Use a semaphore to wait for completion
            dispatch_semaphore_t sem = dispatch_semaphore_create (0);

            [synthesizer writeUtterance: utterance
                       toBufferCallback: ^(AVAudioBuffer* _Nonnull buffer)
            {
                if (requestGeneration != pimpl->cancelGeneration.load())
                {
                    [synthesizer stopSpeakingAtBoundary: AVSpeechBoundaryImmediate];
                    dispatch_semaphore_signal (sem);
                    return;
                }

                AVAudioPCMBuffer* pcm = (AVAudioPCMBuffer*) buffer;

                if (pcm.frameLength == 0)
                {
                    // Empty buffer signals completion
                    dispatch_semaphore_signal (sem);
                    return;
                }

                if (nativeSampleRate == 0.0)
                    nativeSampleRate = pcm.format.sampleRate;

                const float* data = pcm.floatChannelData[0];
                auto frameCount = pcm.frameLength;
                collectedSamples.insert (collectedSamples.end(), data, data + frameCount);
            }];

            // Wait with timeout (30 seconds for long text)
            long result = dispatch_semaphore_wait (sem, dispatch_time (DISPATCH_TIME_NOW, 30LL * NSEC_PER_SEC));
            {
                juce::SpinLock::ScopedLockType lock (pimpl->synthesizerLock);
                if (pimpl->currentSynthesizer == synthesizer)
                    pimpl->currentSynthesizer = nil;
            }

            if (requestGeneration != pimpl->cancelGeneration.load())
            {
                pimpl->state.store (TTSState::Idle);
                return;
            }

            if (result != 0)
            {
                [synthesizer stopSpeakingAtBoundary: AVSpeechBoundaryImmediate];
                pimpl->state.store (TTSState::Error);
                if (error)
                    error ("TTS synthesis timed out");
                return;
            }

            if (collectedSamples.empty() || nativeSampleRate == 0.0)
            {
                pimpl->state.store (TTSState::Error);
                if (error)
                    error ("TTS produced no audio");
                return;
            }

            // Build AudioBuffer — return full untrimmed buffer (trimming is now at playback time)
            int totalLength = (int) collectedSamples.size();
            juce::AudioBuffer<float> audioBuffer (1, totalLength);
            audioBuffer.copyFrom (0, 0, collectedSamples.data(), totalLength);

            pimpl->state.store (TTSState::Ready);

            if (complete)
                complete (std::move (audioBuffer), nativeSampleRate);
        }
    });
}

void AVSpeechTTSEngine::cancelSynthesis()
{
    pimpl->cancelGeneration.fetch_add (1);
    pimpl->worker.clearQueue();

    {
        juce::SpinLock::ScopedLockType lock (pimpl->synthesizerLock);
        if (pimpl->currentSynthesizer != nil)
            [pimpl->currentSynthesizer stopSpeakingAtBoundary: AVSpeechBoundaryImmediate];
    }

    pimpl->state.store (TTSState::Idle);
}

TTSState AVSpeechTTSEngine::getState() const
{
    return pimpl->state.load();
}
