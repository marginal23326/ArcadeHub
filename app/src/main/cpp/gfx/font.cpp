#include "gfx/font.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/math.h"

namespace {

struct Reader {
    const uint8_t* cursor;
    const uint8_t* end;
    bool ok = true;

    template <typename T>
    T read() {
        T value{};
        if (!ok || static_cast<size_t>(end - cursor) < sizeof(T)) {
            ok = false;
            return value;
        }
        std::memcpy(&value, cursor, sizeof(T));  // assets are little-endian, like the device
        cursor += sizeof(T);
        return value;
    }
};

}  // namespace

const Glyph* FontFace::find(uint32_t codepoint) const {
    const auto it = std::lower_bound(
        glyphs.begin(), glyphs.end(), codepoint,
        [](const Glyph& g, uint32_t cp) { return g.codepoint < cp; });
    return it != glyphs.end() && it->codepoint == codepoint ? &*it : nullptr;
}

bool Font::parse(const std::vector<uint8_t>& data) {
    Reader in{data.data(), data.data() + data.size()};
    if (in.read<uint32_t>() != 0x31464841u) return false;  // "AHF1"

    atlasWidth = in.read<uint16_t>();
    atlasHeight = in.read<uint16_t>();
    const int faceCount = in.read<uint16_t>();
    in.read<uint16_t>();
    if (faceCount != static_cast<int>(TextStyle::Count)) return false;

    for (FontFace& face : faces) {
        face.pixelSize = in.read<uint16_t>();
        const int glyphCount = in.read<uint16_t>();
        face.capHeight = in.read<float>();
        face.glyphs.resize(glyphCount);
        for (Glyph& g : face.glyphs) {
            g.codepoint = in.read<uint32_t>();
            g.x = in.read<uint16_t>();
            g.y = in.read<uint16_t>();
            g.w = in.read<uint16_t>();
            g.h = in.read<uint16_t>();
            g.bearingX = in.read<int16_t>();
            g.bearingY = in.read<int16_t>();
            g.advance = in.read<float>();
        }
    }

    const size_t size = static_cast<size_t>(atlasWidth) * atlasHeight;
    if (!in.ok || static_cast<size_t>(in.end - in.cursor) != size) return false;
    pixels.assign(in.cursor, in.end);
    addSprites();
    return true;
}

void Font::addSprites() {
    int top = 8;  // first row below every glyph
    for (const FontFace& face : faces) {
        for (const Glyph& g : face.glyphs) top = std::max(top, g.y + g.h + 2);
    }

    constexpr int kDiameters[kDiscs] = {160, 64, 28};
    constexpr int kGlow = 128;
    constexpr int kPad = 2;
    const int height = kDiameters[0] + 2 * kPad;
    if (top + height > atlasHeight) {  // grow the atlas if the glyphs filled it
        atlasHeight = top + height;
        pixels.resize(static_cast<size_t>(atlasWidth) * atlasHeight, 0);
    }

    int x = 0;
    auto stamp = [&](int extent, bool soft) {
        const AtlasSprite sprite{static_cast<uint16_t>(x), static_cast<uint16_t>(top),
                                 static_cast<uint16_t>(extent + 2 * kPad),
                                 static_cast<uint16_t>(extent)};
        const float center = sprite.cell * 0.5f;
        const float radius = extent * 0.5f;
        for (int py = 0; py < sprite.cell; ++py) {
            for (int px = 0; px < sprite.cell; ++px) {
                const float d = std::hypot(px + 0.5f - center, py + 0.5f - center);
                const float fall = saturate(1.0f - d / radius);
                const float coverage = soft ? fall * fall : saturate(radius - d + 0.5f);
                pixels[static_cast<size_t>(top + py) * atlasWidth + x + px] =
                    static_cast<uint8_t>(coverage * 255.0f + 0.5f);
            }
        }
        x += sprite.cell + 2;
        return sprite;
    };
    for (int i = 0; i < kDiscs; ++i) discs[i] = stamp(kDiameters[i], false);
    glow = stamp(kGlow, true);
}

uint32_t nextCodepoint(const char*& cursor, const char* end) {
    const auto first = static_cast<uint8_t>(*cursor++);
    if (first < 0x80) return first;
    int extra = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
    uint32_t cp = first & (0x3F >> extra);
    while (extra-- > 0 && cursor < end) {
        cp = (cp << 6) | (static_cast<uint8_t>(*cursor++) & 0x3F);
    }
    return cp;
}
