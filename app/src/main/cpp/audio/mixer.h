#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "audio/sound_list.h"

struct stb_vorbis;

// Minimal mixer: one-shot effects plus a looping music track. play(), stop()
// and music() are called from the game thread and render() from the audio
// callback; they meet in a lock-free ring buffer and two atomics.
class Mixer {
public:
    // Parses a WAV, 16-bit PCM or IMA ADPCM. Call before the audio stream starts.
    bool load(Sfx id, const std::vector<uint8_t>& wav);
    // Takes an Ogg Vorbis file, which is decoded as it plays.
    bool loadMusic(Music id, std::vector<uint8_t> ogg);

    void play(Sfx id, float pitch = 1.0f, float volume = 1.0f);
    void stop(Sfx id);  // Sfx::Count stops every effect
    // Fades to a track (Music::Count for silence) or to a new level of it.
    void music(Music track, float level = 1.0f);
    void setEnabled(bool enabled) { enabled_.store(enabled, std::memory_order_relaxed); }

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
        float pitch;  // negative to stop the sound instead
        float volume;
    };
    struct Voice {
        const Sound* sound = nullptr;
        double position = 0.0;  // in source frames
        float pitch = 1.0f;
        int gain = 0;  // Q8
    };

    struct CloseVorbis {
        void operator()(stb_vorbis* decoder) const;
    };
    struct Track {
        std::vector<uint8_t> file;  // the decoder reads from this
        std::unique_ptr<stb_vorbis, CloseVorbis> decoder;
        int rate = 22050;
    };
    // A track being played: two decoded frames to interpolate between, and a
    // block of stereo frames read ahead of them. The decoder's place in the file
    // is kept by the track, which only ever belongs to one deck at a time.
    struct Deck {
        static constexpr int kBlock = 256;
        const Track* track = nullptr;
        int16_t block[kBlock * 2] = {};
        int at = 0, count = 0;  // frames of the block used and held
        int previous[2] = {}, next[2] = {};
        double fraction = 0.0;
        float gain = 0.0f;
    };

    static constexpr int kVoices = 20;
    static constexpr uint32_t kQueueSize = 64;  // power of two

    void push(const Command& command);
    void startVoice(const Command& command);
    void startDecks();
    void mixMusic(int32_t* mixed, int count, int outputRate);
    static void advance(Deck& deck);

    Sound sounds_[static_cast<int>(Sfx::Count)];
    Command queue_[kQueueSize]{};
    std::atomic<uint32_t> head_{0};  // written by the game thread
    std::atomic<uint32_t> tail_{0};  // written by the audio thread
    Voice voices_[kVoices];
    std::atomic<bool> enabled_{true};

    Track tracks_[static_cast<int>(Music::Count)];
    std::atomic<int> wantedTrack_{static_cast<int>(Music::Count)};
    std::atomic<float> wantedLevel_{1.0f};
    Deck decks_[2];  // the current track and the one fading out
    int deck_ = 0;
};
