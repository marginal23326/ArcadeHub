#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

// Text styles map 1:1 to faces baked by tools/bake_assets.py (same order).
enum class TextStyle { Caption, Body, Label, Heading, Title, Display, Count };

struct Glyph {
    uint32_t codepoint;
    uint16_t x, y, w, h;
    int16_t bearingX, bearingY;
    float advance;
};

struct FontFace {
    float pixelSize = 0.0f;
    float capHeight = 0.0f;
    std::vector<Glyph> glyphs;  // sorted by codepoint

    const Glyph* find(uint32_t codepoint) const;
};

// Pre-rasterised glyph atlas (assets/font.bin). Contains a white block at the
// origin so that solid shapes and text can share one texture and draw call.
struct Font {
    int atlasWidth = 0;
    int atlasHeight = 0;
    std::vector<uint8_t> pixels;  // 8-bit coverage
    FontFace faces[static_cast<int>(TextStyle::Count)];

    bool parse(const std::vector<uint8_t>& data);
};

// Decodes one UTF-8 code point and advances the cursor.
uint32_t nextCodepoint(const char*& cursor, const char* end);
