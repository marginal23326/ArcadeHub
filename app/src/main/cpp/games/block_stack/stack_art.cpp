#include "games/block_stack/stack_art.h"

#include <algorithm>
#include <cmath>

#include "games/block_stack/iso_block.h"
#include "games/block_stack/stack_icons.h"
#include "games/block_stack/stack_scenery.h"

namespace stack {

namespace {

constexpr Color kWhite = rgb(0xFFFFFF);
constexpr Color kNight = rgb(0x120F24);

// A point on a face: u runs along it, v up it.
struct Face {
    Vec2 origin, along, up;
    Vec2 at(float u, float v) const { return origin + along * u + up * v; }
};

void pane(Renderer& r, const Face& f, float u0, float v0, float u1, float v1, Color color) {
    r.quad(f.at(u0, v1), f.at(u1, v1), f.at(u1, v0), f.at(u0, v0), color);
}

// Which windows are lit is a record of the drop: all of them for a perfect.
bool lit(const Look& look, int face, int column) {
    if (look.index == 0) return hash01(face * 31 + column) > 0.72f;
    switch (look.grade) {
        case Grade::Perfect: return true;
        case Grade::Great: return hash01(look.index * 97 + face * 31 + column) > 0.3f;
        case Grade::Good: return hash01(look.index * 97 + face * 31 + column) > 0.68f;
        default: return false;
    }
}

// One row of windows along a face of the given length. Every zone builds its own.
void windows(Renderer& r, const Face& f, float length, float height, const Look& look, int face,
             Color wall) {
    constexpr float kBay = 50.0f;
    const int columns = static_cast<int>((length - 8.0f) / kBay);
    const int count = std::max(columns, length >= 34.0f ? 1 : 0);
    if (count == 0) return;
    const float bay = length / count;
    const Color glow = zone(look.style).window;
    const Color dark = mix(wall, kNight, 0.55f);
    const float v0 = height * 0.2f, v1 = height * 0.7f;

    for (int i = 0; i < count; ++i) {
        const float c = bay * (i + 0.5f);
        const bool on = lit(look, face, i);
        const Color fill = on ? shade(glow, face == 0 ? 1.0f : 0.9f) : dark;
        switch (look.style) {
            case 1:  // curtain wall: tall panes
                pane(r, f, c - 15.0f, v0 - 3.0f, c - 3.0f, v1 + 5.0f, fill);
                pane(r, f, c + 3.0f, v0 - 3.0f, c + 15.0f, v1 + 5.0f, fill);
                break;
            case 2: {  // arches
                pane(r, f, c - 10.0f, v0, c + 10.0f, v1 - 4.0f, fill);
                const Vec2 arch[3] = {f.at(c - 10.0f, v1 - 4.0f), f.at(c, v1 + 7.0f), f.at(c + 10.0f, v1 - 4.0f)};
                r.polygon(arch, 3, fill);
                break;
            }
            case 3:  // shuttered pairs
                pane(r, f, c - 13.0f, v0 + 3.0f, c - 3.0f, v1, fill);
                pane(r, f, c + 3.0f, v0 + 3.0f, c + 13.0f, v1, fill);
                break;
            case 4:  // ice diamonds
                r.quad(f.at(c, v1 + 6.0f), f.at(c + 11.0f, (v0 + v1) * 0.5f), f.at(c, v0 - 4.0f),
                       f.at(c - 11.0f, (v0 + v1) * 0.5f), fill);
                break;
            case 5: {  // portholes
                const Vec2 p = f.at(c, height * 0.46f);
                r.ellipse(p, 10.0f, 10.0f, shade(wall, 0.6f));
                r.ellipse(p, 7.0f, 7.0f, fill);
                break;
            }
            case 6: {  // crystal slits
                const Vec2 gem[6] = {f.at(c, v1 + 7.0f), f.at(c + 7.0f, v1 - 3.0f), f.at(c + 7.0f, v0 + 3.0f),
                                     f.at(c, v0 - 5.0f), f.at(c - 7.0f, v0 + 3.0f), f.at(c - 7.0f, v1 - 3.0f)};
                r.polygon(gem, 6, fill);
                break;
            }
            default:  // warm square windows with sills
                pane(r, f, c - 11.0f, v0, c + 11.0f, v1, fill);
                pane(r, f, c - 14.0f, v0 - 4.0f, c + 14.0f, v0, shade(wall, 1.22f));
                break;
        }
    }
}

// Marks that make a special floor unmistakable.
void trimmings(Renderer& r, const Face& f, float length, float height, const Look& look) {
    switch (look.special) {
        case Special::Gold: {
            // A glint that travels along the face.
            const float u = std::fmod(look.time * 260.0f, length + 200.0f) - 60.0f;
            const float a = clampf(u, 0.0f, length), b = clampf(u + 34.0f, 0.0f, length);
            const float c = clampf(u + 56.0f, 0.0f, length), d = clampf(u + 22.0f, 0.0f, length);
            r.quad(f.at(d, height), f.at(c, height), f.at(b, 0.0f), f.at(a, 0.0f), kWhite.alpha(0.6f));
            break;
        }
        case Special::Magnet:
            for (float u = 14.0f; u + 26.0f < length; u += 52.0f) {
                r.quad(f.at(u + 12.0f, height * 0.72f), f.at(u + 26.0f, height * 0.72f),
                       f.at(u + 14.0f, height * 0.2f), f.at(u, height * 0.2f), kWhite.alpha(0.85f));
            }
            break;
        case Special::Comet:
            pane(r, f, 0.0f, height * 0.3f, length, height * 0.46f, rgb(0xFFF2B0));
            pane(r, f, 0.0f, height * 0.62f, length, height * 0.72f, rgb(0xFFF2B0).alpha(0.7f));
            break;
        default:
            break;
    }
}

}  // namespace

Color floorColor(const Look& look) {
    if (look.index == 0) return rgb(0x8B8494);
    switch (look.special) {
        case Special::Gold:
        case Special::Magnet:
        case Special::Comet: return specialColor(look.special);
        case Special::Prism: return hsv(std::fmod(look.time * 110.0f + look.index * 23.0f, 360.0f), 0.42f, 1.0f);
        default: break;
    }
    const Zone& z = zone(look.style);
    const int step = look.index % BlockStackGame::kZoneFloors;
    // Alternate floors sit a shade apart, so each one reads on its own.
    const float value = z.value - (look.index % 2 ? 0.055f : 0.0f);
    return hsv(z.hue + step * z.hueStep + 360.0f, z.saturation, value);
}

void drawIsoFloor(Renderer& r, Vec2 origin, float x, float z, float y, float width, float depth,
                  float height, const Look& look) {
    const float x0 = x - width * 0.5f, x1 = x + width * 0.5f;
    const float z0 = z - depth * 0.5f, z1 = z + depth * 0.5f;
    const float top = y + height;
    const Color color = floorColor(look);
    const Color left = shade(color, 0.76f);
    const Color right = shade(color, 0.55f);

    const Vec2 a = isoPoint(origin, x0, y, z1);  // bottom of the left corner
    const Vec2 b = isoPoint(origin, x1, y, z1);  // bottom of the front edge
    const Vec2 c = isoPoint(origin, x1, y, z0);  // bottom of the right corner
    const Vec2 up{0.0f, -1.0f};
    const Vec2 rise = up * height;
    r.quad(a + rise, b + rise, b, a, left);
    r.quad(b + rise, c + rise, c, b, right);

    if (look.detail && height >= 30.0f) {
        const Face front{a, {0.866f, 0.5f}, up};
        const Face side{b, {0.866f, -0.5f}, up};
        // The foundation is tall: it gets one row near its top, then plain stone.
        const float row = std::min(height, BlockStackGame::kHeight);
        const Face frontTop{a + up * (height - row), front.along, up};
        const Face sideTop{b + up * (height - row), side.along, up};
        if (look.special == Special::None || look.grade != Grade::None) {
            windows(r, frontTop, width, row, look, 0, left);
            windows(r, sideTop, depth, row, look, 1, right);
        }
        if (look.special != Special::None) {
            trimmings(r, front, width, height, look);
            trimmings(r, side, depth, height, look);
        }
        // A cornice catching the light.
        pane(r, frontTop, 0.0f, row - 6.0f, width, row, mix(left, kWhite, 0.28f));
        pane(r, sideTop, 0.0f, row - 6.0f, depth, row, mix(right, kWhite, 0.18f));
        if (height > row + 8.0f) {  // courses of stone
            for (float v = height - row - 6.0f; v > 0.0f; v -= 58.0f) {
                pane(r, front, 0.0f, v - 4.0f, width, v, shade(left, 0.82f));
                pane(r, side, 0.0f, v - 4.0f, depth, v, shade(right, 0.82f));
            }
        }
    }

    const Vec2 t0 = isoPoint(origin, x0, top, z0), t1 = isoPoint(origin, x1, top, z0);
    const Vec2 t2 = isoPoint(origin, x1, top, z1), t3 = isoPoint(origin, x0, top, z1);
    r.quad(t0, t1, t2, t3, color);
    if (look.detail && width > 44.0f && depth > 44.0f) {
        constexpr float kRim = 11.0f;
        r.quad(isoPoint(origin, x0 + kRim, top, z0 + kRim), isoPoint(origin, x1 - kRim, top, z0 + kRim),
               isoPoint(origin, x1 - kRim, top, z1 - kRim), isoPoint(origin, x0 + kRim, top, z1 - kRim),
               shade(color, 0.9f));
    }
}

void drawTumbling(Renderer& r, Vec2 origin, float x, float y, float z, float width, float height,
                  float depth, bool aboutX, float angle, Color color) {
    const float cs = std::cos(angle), sn = std::sin(angle);
    struct V3 {
        float x, y, z;
    };
    const auto turn = [&](V3 p) -> V3 {
        if (aboutX) return {p.x, p.y * cs - p.z * sn, p.y * sn + p.z * cs};
        return {p.x * cs - p.y * sn, p.x * sn + p.y * cs, p.z};
    };
    const auto project = [&](V3 p) {
        const V3 q = turn(p);
        return isoPoint(origin, x + q.x, y + q.y, z + q.z);
    };
    const float hx = width * 0.5f, hy = height * 0.5f, hz = depth * 0.5f;
    struct Side {
        V3 normal, corner[4];
    };
    const Side sides[6] = {
        {{1, 0, 0}, {{hx, hy, hz}, {hx, hy, -hz}, {hx, -hy, -hz}, {hx, -hy, hz}}},
        {{-1, 0, 0}, {{-hx, hy, -hz}, {-hx, hy, hz}, {-hx, -hy, hz}, {-hx, -hy, -hz}}},
        {{0, 1, 0}, {{-hx, hy, -hz}, {hx, hy, -hz}, {hx, hy, hz}, {-hx, hy, hz}}},
        {{0, -1, 0}, {{-hx, -hy, hz}, {hx, -hy, hz}, {hx, -hy, -hz}, {-hx, -hy, -hz}}},
        {{0, 0, 1}, {{-hx, hy, hz}, {hx, hy, hz}, {hx, -hy, hz}, {-hx, -hy, hz}}},
        {{0, 0, -1}, {{hx, hy, -hz}, {-hx, hy, -hz}, {-hx, -hy, -hz}, {hx, -hy, -hz}}},
    };
    for (const Side& side : sides) {
        const V3 n = turn(side.normal);
        if (n.x + n.y + n.z <= 0.01f) continue;  // faces away
        const float light = clampf(0.66f + 0.34f * n.y + 0.1f * n.z - 0.1f * n.x, 0.35f, 1.0f);
        r.quad(project(side.corner[0]), project(side.corner[1]), project(side.corner[2]),
               project(side.corner[3]), shade(color, light));
    }
}

void drawFrontFloor(Renderer& r, Vec2 center, float width, float height, float angle,
                    const Look& look) {
    const Vec2 along = fromAngle(angle);
    const Vec2 up{along.y, -along.x};
    const Vec2 base = center - along * (width * 0.5f) - up * (height * 0.5f);
    const Face f{base, along, up};
    const Color color = floorColor(look);
    const Color wall = shade(color, 0.86f);
    const Vec2 deep{20.0f, -13.0f};  // towards the back

    // Roof and side, then the front over their edges.
    r.quad(f.at(0.0f, height), f.at(0.0f, height) + deep, f.at(width, height) + deep, f.at(width, height), color);
    r.quad(f.at(width, height), f.at(width, height) + deep, f.at(width, 0.0f) + deep, f.at(width, 0.0f),
           shade(color, 0.55f));
    pane(r, f, 0.0f, 0.0f, width, height, wall);
    if (!look.detail) return;

    const float story = height * 0.82f;
    const Face inner{f.at(8.0f, 6.0f), along, up};
    // Two storeys of windows read as one floor module.
    Look upper = look;
    windows(r, inner, width - 16.0f, story, upper, 0, wall);
    trimmings(r, f, width, height, look);
    pane(r, f, -5.0f, height - 10.0f, width + 5.0f, height, mix(color, kWhite, 0.3f));
    pane(r, f, -3.0f, 0.0f, width + 3.0f, 8.0f, shade(color, 0.66f));
    pane(r, f, 0.0f, 8.0f, 7.0f, height - 10.0f, shade(wall, 0.82f));
    pane(r, f, width - 7.0f, 8.0f, width, height - 10.0f, shade(wall, 0.82f));
}

}  // namespace stack
