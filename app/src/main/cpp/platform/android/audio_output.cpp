#include "platform/android/audio_output.h"

#include <android/log.h>

void AudioOutput::start() {
    if (stream_) return;
    AAudioStreamBuilder* builder = nullptr;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) return;
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
    AAudioStreamBuilder_setChannelCount(builder, 2);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setContentType(builder, AAUDIO_CONTENT_TYPE_SONIFICATION);
    AAudioStreamBuilder_setDataCallback(builder, onData, this);
    AAudioStreamBuilder_setErrorCallback(builder, onError, this);

    const aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &stream_);
    AAudioStreamBuilder_delete(builder);
    if (result != AAUDIO_OK) {
        __android_log_print(ANDROID_LOG_WARN, "ArcadeHub", "audio unavailable: %d", result);
        stream_ = nullptr;
        return;
    }
    sampleRate_ = AAudioStream_getSampleRate(stream_);
    AAudioStream_setBufferSizeInFrames(stream_, AAudioStream_getFramesPerBurst(stream_) * 2);
    if (AAudioStream_requestStart(stream_) != AAUDIO_OK) {
        AAudioStream_close(stream_);
        stream_ = nullptr;
    }
}

void AudioOutput::stop() {
    if (!stream_) return;
    AAudioStream_requestStop(stream_);
    AAudioStream_close(stream_);
    stream_ = nullptr;
}

void AudioOutput::recover(float dt) {
    if (failed_.exchange(false)) stop();
    if (stream_) {
        retryDelay_ = 1.0f;
        return;
    }
    retryIn_ -= dt;
    if (retryIn_ > 0.0f) return;
    start();
    retryIn_ = retryDelay_;
    retryDelay_ = retryDelay_ < 30.0f ? retryDelay_ * 2.0f : retryDelay_;
}

aaudio_data_callback_result_t AudioOutput::onData(AAudioStream*, void* self, void* data,
                                                  int32_t frames) {
    auto* output = static_cast<AudioOutput*>(self);
    output->mixer_.render(static_cast<int16_t*>(data), frames, output->sampleRate_);
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

void AudioOutput::onError(AAudioStream*, void* self, aaudio_result_t) {
    // The stream must not be closed from this callback; the game thread does it.
    static_cast<AudioOutput*>(self)->failed_ = true;
}
