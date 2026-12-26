#include "gfx/font.h"

#include <algorithm>
#include <cstring>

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
    return true;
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
