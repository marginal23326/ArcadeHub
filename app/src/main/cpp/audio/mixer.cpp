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

}  // namespace

bool Mixer::load(Sfx id, const std::vector<uint8_t>& wav) {
    if (wav.size() < 12 || std::memcmp(wav.data(), "RIFF", 4) != 0 ||
        std::memcmp(wav.data() + 8, "WAVE", 4) != 0) {
        return false;
    }
    Sound sound;
    bool haveFormat = false;
    size_t pos = 12;
    while (pos + 8 <= wav.size()) {
        const uint8_t* chunk = wav.data() + pos;
        const size_t size = std::min<size_t>(readU32(chunk + 4), wav.size() - pos - 8);
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            const int format = readU16(chunk + 8);
            sound.channels = readU16(chunk + 10);
            sound.rate = static_cast<int>(readU32(chunk + 12));
            const int bits = readU16(chunk + 22);
            haveFormat = format == 1 && bits == 16 && (sound.channels == 1 || sound.channels == 2) &&
                         sound.rate > 0;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            sound.samples.resize(size / sizeof(int16_t));
            std::memcpy(sound.samples.data(), chunk + 8, sound.samples.size() * sizeof(int16_t));
        }
        pos += 8 + size + (size & 1);
    }
    if (!haveFormat || sound.samples.empty()) return false;
    sounds_[static_cast<int>(id)] = std::move(sound);
    return true;
}

void Mixer::play(Sfx id, float pitch, float volume) {
    if (!enabled_) return;
    const uint32_t head = head_.load(std::memory_order_relaxed);
    if (head - tail_.load(std::memory_order_acquire) >= kQueueSize) return;  // drop when full
    queue_[head % kQueueSize] = {id, pitch, volume};
    head_.store(head + 1, std::memory_order_release);
}

void Mixer::startVoice(const Command& command) {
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
