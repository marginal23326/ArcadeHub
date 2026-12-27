#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <vector>

enum class Sfx {
    Select, Error, Place, Perfect, Swoosh, Attach, Pop,
    GameOver1, GameOver2, GameOver3, GameOver4,
    Count
};

// Minimal sound effect mixer. play() is called from the game thread and
// render() from the audio callback; they meet in a lock-free ring buffer.
class Mixer {
public:
    // Parses a 16-bit PCM WAV. Call before the audio stream starts.
    bool load(Sfx id, const std::vector<uint8_t>& wav);

    void play(Sfx id, float pitch = 1.0f, float volume = 1.0f);
    void setEnabled(bool enabled) { enabled_ = enabled; }

    // Writes interleaved stereo.
    void render(int16_t* out, int frames, int outputRate);

private:
    struct Sound {
        std::vector<int16_t> samples;  // interleaved
        int channels = 1;
        int rate = 44100;
    };
    struct Command {
        Sfx id;
        float pitch;
        float volume;
    };
    struct Voice {
        const Sound* sound = nullptr;
        double position = 0.0;  // in source frames
        float pitch = 1.0f;
        int gain = 0;  // Q8
    };

    static constexpr int kVoices = 10;
    static constexpr uint32_t kQueueSize = 32;  // power of two

    void startVoice(const Command& command);

    Sound sounds_[static_cast<int>(Sfx::Count)];
    Command queue_[kQueueSize]{};
    std::atomic<uint32_t> head_{0};  // written by the game thread
    std::atomic<uint32_t> tail_{0};  // written by the audio thread
    Voice voices_[kVoices];
    bool enabled_ = true;
};
