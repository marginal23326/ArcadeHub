#pragma once

#include <aaudio/AAudio.h>

#include <atomic>

#include "audio/mixer.h"

// Plays the mixer through AAudio.
class AudioOutput {
public:
    explicit AudioOutput(Mixer& mixer) : mixer_(mixer) {}
    ~AudioOutput() { stop(); }

    void start();
    void stop();
    void recover(float dt);  // reopens a lost or missing stream; call while playing

private:
    static aaudio_data_callback_result_t onData(AAudioStream*, void* self, void* data,
                                                int32_t frames);
    static void onError(AAudioStream*, void* self, aaudio_result_t error);

    Mixer& mixer_;
    AAudioStream* stream_ = nullptr;
    int sampleRate_ = 48000;
    std::atomic<bool> failed_{false};
    float retryDelay_ = 1.0f;  // doubles after each failed attempt
    float retryIn_ = 0.0f;
};
