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
    uint16_t ascii[128] = {};   // index into glyphs plus one, 0 if absent

    const Glyph* find(uint32_t codepoint) const;
};

// A square cell of the atlas holding a generated shape.
struct AtlasSprite {
    uint16_t x = 0, y = 0;
    uint16_t cell = 0;    // width of the cell in texels
    uint16_t extent = 0;  // width of the shape inside it
};

// A rectangle of the atlas holding game art: coverage plus baked shading.
struct AtlasArt {
    uint16_t x = 0, y = 0, w = 0, h = 0;
};

// Pre-rasterised glyph atlas (assets/font.bin). Contains a white block at the
// origin so that solid shapes and text can share one texture and draw call.
struct Font {
    int atlasWidth = 0;
    int atlasHeight = 0;
    std::vector<uint8_t> pixels;  // luminance (premultiplied) and coverage, 2 bytes a texel
    FontFace faces[static_cast<int>(TextStyle::Count)];

    // Smooth discs at three sizes (large first) and a soft radial glow. They are
    // drawn into free rows of the atlas at load, so sprites batch with text.
    static constexpr int kDiscs = 3;
    AtlasSprite discs[kDiscs];
    AtlasSprite glow;

    bool parse(const std::vector<uint8_t>& data);
    // Packs art below the glyphs, growing the atlas. Both planes are w * h bytes.
    // Only before the renderer uploads the atlas.
    AtlasArt addArt(int w, int h, const uint8_t* luminance, const uint8_t* coverage);

private:
    void addSprites();
    int artX_ = 0, artY_ = 0, artRow_ = 0;
};

// Decodes one UTF-8 code point and advances the cursor.
uint32_t nextCodepoint(const char*& cursor, const char* end);
