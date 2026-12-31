#include "gfx/font.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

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
    if (codepoint < 128) return ascii[codepoint] ? &glyphs[ascii[codepoint] - 1] : nullptr;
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
        in.read<uint16_t>();  // pixel size, unused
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
        std::fill(std::begin(face.ascii), std::end(face.ascii), uint16_t{0});
        for (int i = 0; i < glyphCount; ++i) {
            const uint32_t cp = face.glyphs[i].codepoint;
            if (cp < 128) face.ascii[cp] = static_cast<uint16_t>(i + 1);
        }
    }

    const size_t size = static_cast<size_t>(atlasWidth) * atlasHeight;
    if (!in.ok || static_cast<size_t>(in.end - in.cursor) != size) return false;
    pixels.assign(in.cursor, in.end);
    addSprites();

    // Glyphs and shapes are white, so their luminance is their coverage and they
    // tint exactly as an alpha-only texture would.
    std::vector<uint8_t> paired(pixels.size() * 2);
    for (size_t i = 0; i < pixels.size(); ++i) paired[i * 2] = paired[i * 2 + 1] = pixels[i];
    pixels.swap(paired);
    artX_ = artRow_ = 0;
    artY_ = atlasHeight + 2;
    return true;
}

AtlasArt Font::addArt(int w, int h, const uint8_t* luminance, const uint8_t* coverage) {
    constexpr int kGap = 3;  // keeps linear filtering from bleeding
    if (artX_ + w > atlasWidth) {
        artX_ = 0;
        artY_ += artRow_ + kGap;
        artRow_ = 0;
    }
    if (artY_ + h + kGap > atlasHeight) {
        atlasHeight = artY_ + h + kGap;
        pixels.resize(static_cast<size_t>(atlasWidth) * atlasHeight * 2, 0);
    }
    for (int y = 0; y < h; ++y) {
        uint8_t* out = &pixels[(static_cast<size_t>(artY_ + y) * atlasWidth + artX_) * 2];
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            out[x * 2] = static_cast<uint8_t>(luminance[i] * coverage[i] / 255);
            out[x * 2 + 1] = coverage[i];
        }
    }
    const AtlasArt art{static_cast<uint16_t>(artX_), static_cast<uint16_t>(artY_),
                       static_cast<uint16_t>(w), static_cast<uint16_t>(h)};
    artX_ += w + kGap;
    artRow_ = std::max(artRow_, h);
    return art;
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
