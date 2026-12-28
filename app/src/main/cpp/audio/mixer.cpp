#include "audio/mixer.h"

#include <algorithm>
#include <cstring>

namespace {

uint32_t readU32(const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

uint16_t readU16(const uint8_t* p) {
    uint16_t v;
    std::memcpy(&v, p, sizeof(v));
    return v;
}

struct Wav {
    int format = 0, channels = 0, rate = 0, blockBytes = 0, bits = 0;
    uint32_t frames = 0;  // from the "fact" chunk of compressed files
    size_t data = 0, size = 0;
};

bool parseWav(const std::vector<uint8_t>& file, Wav& wav) {
    if (file.size() < 12 || std::memcmp(file.data(), "RIFF", 4) != 0 ||
        std::memcmp(file.data() + 8, "WAVE", 4) != 0) {
        return false;
    }
    size_t pos = 12;
    while (pos + 8 <= file.size()) {
        const uint8_t* chunk = file.data() + pos;
        const size_t size = std::min<size_t>(readU32(chunk + 4), file.size() - pos - 8);
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            wav.format = readU16(chunk + 8);
            wav.channels = readU16(chunk + 10);
            wav.rate = static_cast<int>(readU32(chunk + 12));
            wav.blockBytes = readU16(chunk + 20);
            wav.bits = readU16(chunk + 22);
        } else if (std::memcmp(chunk, "fact", 4) == 0 && size >= 4) {
            wav.frames = readU32(chunk + 8);
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            wav.data = pos + 8;
            wav.size = size;
        }
        pos += 8 + size + (size & 1);
    }
    return (wav.channels == 1 || wav.channels == 2) && wav.rate > 0 && wav.size > 0;
}

constexpr int kImaStep[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,
    25,    28,    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,
    88,    97,    107,   118,   130,   143,   157,   173,   190,   209,   230,   253,   279,
    307,   337,   371,   408,   449,   494,   544,   598,   658,   724,   796,   876,   963,
    1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,  2272,  2499,  2749,  3024,  3327,
    3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,  9493,  10442, 11487,
    12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int kImaIndex[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

constexpr float kMusicGain = 0.7f;
constexpr float kFadeSeconds = 1.2f;

}  // namespace

bool Mixer::load(Sfx id, const std::vector<uint8_t>& file) {
    Wav wav;
    if (!parseWav(file, wav) || wav.format != 1 || wav.bits != 16) return false;
    Sound sound;
    sound.channels = wav.channels;
    sound.rate = wav.rate;
    sound.samples.resize(wav.size / sizeof(int16_t));
    std::memcpy(sound.samples.data(), file.data() + wav.data, sound.samples.size() * sizeof(int16_t));
    if (sound.samples.empty()) return false;
    sounds_[static_cast<int>(id)] = std::move(sound);
    return true;
}

bool Mixer::loadMusic(Music id, std::vector<uint8_t> file) {
    constexpr int kImaAdpcm = 0x11;
    Wav wav;
    if (!parseWav(file, wav) || wav.format != kImaAdpcm || wav.blockBytes <= 4 * wav.channels) {
        return false;
    }
    Track track;
    track.data = wav.data;
    track.channels = wav.channels;
    track.rate = wav.rate;
    track.blockBytes = wav.blockBytes;
    track.blockFrames = (wav.blockBytes - 4 * wav.channels) * 2 / wav.channels + 1;
    const uint32_t stored = static_cast<uint32_t>(wav.size / wav.blockBytes) * track.blockFrames;
    track.frames = wav.frames ? std::min(wav.frames, stored) : stored;
    if (track.frames == 0) return false;
    track.file = std::move(file);
    tracks_[static_cast<int>(id)] = std::move(track);
    return true;
}

void Mixer::play(Sfx id, float pitch, float volume) {
    if (enabled_.load(std::memory_order_relaxed)) push({id, pitch, volume});
}

void Mixer::stop(Sfx id) { push({id, -1.0f, 0.0f}); }

void Mixer::music(Music track, float level) {
    wantedLevel_.store(level, std::memory_order_relaxed);
    wantedTrack_.store(static_cast<int>(track), std::memory_order_relaxed);
}

void Mixer::push(const Command& command) {
    const uint32_t head = head_.load(std::memory_order_relaxed);
    if (head - tail_.load(std::memory_order_acquire) >= kQueueSize) return;  // drop when full
    queue_[head % kQueueSize] = command;
    head_.store(head + 1, std::memory_order_release);
}

// Decodes the next frame of an IMA ADPCM stream into deck.next, looping.
void Mixer::decode(Deck& deck) {
    const Track& track = *deck.track;
    if (deck.frame >= track.frames) deck.frame = 0;
    const int channels = track.channels;
    const uint8_t* block = track.file.data() + track.data +
                           static_cast<size_t>(deck.frame / track.blockFrames) * track.blockBytes;
    const int at = static_cast<int>(deck.frame % track.blockFrames);
    for (int c = 0; c < channels; ++c) {
        if (at == 0) {  // each block opens with a whole sample
            deck.predictor[c] = static_cast<int16_t>(readU16(block + 4 * c));
            deck.index[c] = std::min<int>(block[4 * c + 2], 88);
        } else {
            // Then nibbles, eight samples of one channel at a time.
            const int n = at - 1;
            const uint8_t byte = block[4 * channels * (1 + n / 8) + 4 * c + n % 8 / 2];
            const int nibble = n % 2 ? byte >> 4 : byte & 15;
            const int step = kImaStep[deck.index[c]];
            int delta = step >> 3;
            if (nibble & 4) delta += step;
            if (nibble & 2) delta += step >> 1;
            if (nibble & 1) delta += step >> 2;
            deck.predictor[c] = std::max(
                -32768, std::min(32767, deck.predictor[c] + (nibble & 8 ? -delta : delta)));
            deck.index[c] = std::max(0, std::min(88, deck.index[c] + kImaIndex[nibble & 7]));
        }
        deck.previous[c] = deck.next[c];
        deck.next[c] = deck.predictor[c];
    }
    ++deck.frame;
}

void Mixer::startDecks() {
    const int wanted = wantedTrack_.load(std::memory_order_relaxed);
    const Track* track = wanted < static_cast<int>(Music::Count) && !tracks_[wanted].file.empty()
                             ? &tracks_[wanted]
                             : nullptr;
    if (decks_[deck_].track == track) return;
    deck_ = 1 - deck_;
    if (decks_[deck_].track == track) return;  // still fading out: pick it back up
    decks_[deck_] = Deck{};
    decks_[deck_].track = track;
}

void Mixer::mixMusic(int32_t* mixed, int count, int outputRate) {
    startDecks();
    const float level = wantedLevel_.load(std::memory_order_relaxed) * kMusicGain;
    const float fade = static_cast<float>(count) / (outputRate * kFadeSeconds);
    for (int d = 0; d < 2; ++d) {
        Deck& deck = decks_[d];
        if (!deck.track) continue;
        const float goal = d == deck_ ? level : 0.0f;
        deck.gain += std::max(-fade, std::min(fade, goal - deck.gain));
        if (d != deck_ && deck.gain <= 0.0f) {
            deck.track = nullptr;
            continue;
        }
        const int gain = static_cast<int>(deck.gain * 256.0f);
        const double step = static_cast<double>(deck.track->rate) / outputRate;
        const int right = deck.track->channels - 1;
        for (int i = 0; i < count; ++i) {
            for (; deck.fraction >= 1.0; deck.fraction -= 1.0) decode(deck);
            const int blend = static_cast<int>(deck.fraction * 256.0);
            for (int side = 0; side < 2; ++side) {
                const int c = side ? right : 0;
                const int sample = deck.previous[c] + (deck.next[c] - deck.previous[c]) * blend / 256;
                mixed[i * 2 + side] += sample * gain / 256;
            }
            deck.fraction += step;
        }
    }
}

void Mixer::startVoice(const Command& command) {
    if (command.pitch < 0.0f) {
        const Sound* stopped =
            command.id == Sfx::Count ? nullptr : &sounds_[static_cast<int>(command.id)];
        for (Voice& voice : voices_) {
            if (!stopped || voice.sound == stopped) voice.sound = nullptr;
        }
        return;
    }
    const Sound& sound = sounds_[static_cast<int>(command.id)];
    if (sound.samples.empty()) return;
    Voice* target = &voices_[0];
    for (Voice& voice : voices_) {
        if (!voice.sound) {
            target = &voice;
            break;
        }
        if (voice.position > target->position) target = &voice;  // steal the most advanced
    }
    *target = {&sound, 0.0, command.pitch, static_cast<int>(command.volume * 256.0f)};
}

void Mixer::render(int16_t* out, int frames, int outputRate) {
    const uint32_t head = head_.load(std::memory_order_acquire);
    uint32_t tail = tail_.load(std::memory_order_relaxed);
    for (; tail != head; ++tail) startVoice(queue_[tail % kQueueSize]);
    tail_.store(tail, std::memory_order_release);

    constexpr int kChunk = 256;
    int32_t mixed[kChunk * 2];
    while (frames > 0) {
        const int count = std::min(frames, kChunk);
        std::fill(mixed, mixed + count * 2, 0);
        if (enabled_.load(std::memory_order_relaxed)) mixMusic(mixed, count, outputRate);

        for (Voice& voice : voices_) {
            if (!voice.sound) continue;
            const Sound& sound = *voice.sound;
            const int channels = sound.channels;
            const int sourceFrames = static_cast<int>(sound.samples.size()) / channels;
            const double step = static_cast<double>(voice.pitch) * sound.rate / outputRate;

            for (int i = 0; i < count; ++i) {
                const int index = static_cast<int>(voice.position);
                if (index >= sourceFrames) {
                    voice.sound = nullptr;
                    break;
                }
                const int next = std::min(index + 1, sourceFrames - 1);
                const int fraction = static_cast<int>((voice.position - index) * 256.0);
                for (int side = 0; side < 2; ++side) {
                    const int channel = channels == 2 ? side : 0;
                    const int a = sound.samples[index * channels + channel];
                    const int b = sound.samples[next * channels + channel];
                    mixed[i * 2 + side] += ((a + (b - a) * fraction / 256) * voice.gain) / 256;
                }
                voice.position += step;
            }
        }

        for (int i = 0; i < count * 2; ++i) {
            out[i] = static_cast<int16_t>(std::max(-32768, std::min(32767, mixed[i])));
        }
        out += count * 2;
        frames -= count;
    }
}
