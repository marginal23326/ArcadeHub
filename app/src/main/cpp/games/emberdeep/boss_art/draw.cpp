// Which guardian to draw, how each comes apart, and drawBoss itself.
#include "games/emberdeep/boss_art/common.h"

namespace ember::guardians {
namespace {

// The burst: the guardian's pieces thrown wide, then its prize drawn to the hero.
void burst(Renderer& r, const Boss& b, Vec2 c, Vec2 hero, float floor, float time) {
    const float R = b.radius * kTile, t = b.fall - Boss::kBurst;
    const float fade = saturate((Boss::kGone - b.fall) / 0.5f);
    const Tint plain{false, false};
    r.push();
    r.fade(fade);
    for (int i = 0; i < 26; ++i) {
        const float a = i * 2.39996f;  // spread evenly, whatever the count
        const float speed = 260.0f + (i * 137 % 420);
        const float travel = speed * (1.0f - std::exp(-2.0f * t)) * 0.6f;
        const bool drifts = b.index == 3;  // the dark floats off; all else falls
        Vec2 p = c + fromAngle(a) * travel + Vec2{0.0f, drifts ? -120.0f * t : 650.0f * t * t};
        p.y = std::min(p.y, floor - 10.0f);
        const float spin = a + (p.y < floor - 11.0f ? t * (i % 2 ? 7.0f : -7.0f) : 0.0f);
        const float size = R * (0.2f + 0.07f * (i % 4));
        switch (b.index) {
            case 0:
                petal(r, p, spin, size * 2.0f, size * (i % 5 ? 0.55f : 0.18f),
                      plain(i % 5 == 0 ? 0xFFF0D2 : i % 3 ? 0x6C1435 : 0x3F7A2C),
                      plain(i % 5 == 0 ? 0xD9C9A0 : i % 3 ? 0xB02E52 : 0xC8FF4A));
                break;
            case 1: shard(r, p, spin, size * 2.2f, size * 0.4f, plain(0xC3CBFF), plain(0x5B66D6)); break;
            case 2: forgeDebris(r, p, spin, size, i); break;
            case 4: {  // scraps of wing and splinters of bone
                const Vec2 scrap[3] = {p + fromAngle(spin) * (size * 1.8f), p + fromAngle(spin + 2.3f) * size,
                                       p + fromAngle(spin - 2.1f) * (size * 0.6f)};
                shape(r, scrap, 3, plain(i % 4 == 0 ? 0xDCD3BE : i % 2 ? 0x6E4A8C : 0x2B1D42));
                break;
            }
            default: {
                const float shrink = std::max(0.0f, 1.0f - t * 0.6f);
                r.ellipse(p, size * shrink, size * shrink, rgb(i % 3 ? 0x2A1642 : 0xB45CE0).alpha(0.85f));
                break;
            }
        }
    }
    if (b.index == 3) {  // the hood drops, empty, and comes to rest on its lip
        const float drop = std::min(c.y + 900.0f * t * t, floor + R * 0.1f);
        helm(r, {c.x, drop}, R, std::min(t * 1.6f, 0.45f), plain, 1.0f, time);
        for (int i = 0; i < 9; ++i) {  // the stolen fire goes free
            const float a = -kPi * 0.5f + (i - 4) * 0.36f;
            const Vec2 p = c + fromAngle(a) * (420.0f * (1.0f - std::exp(-1.6f * t))) + Vec2{0.0f, -90.0f * t};
            r.glow(p, 44.0f, kFire.alpha(0.6f));
            drawFlame(r, p + Vec2{0.0f, 12.0f}, 30.0f, time + i, kFire, kFireHot);
        }
    }
    r.pop();

    if (b.index == 1) {  // whoever it held goes up with the flame, and is gone
        const float gone = saturate(t / 1.3f);
        const Vec2 p = c + Vec2{std::sin(t * 5.0f) * 16.0f, R * 1.4f - 260.0f * gone};
        const Color soul = rgb(0xFFE3C0).alpha(0.85f * (1.0f - gone));
        r.glow(p, 90.0f, kFire.alpha(0.6f * (1.0f - gone)));
        r.ellipse(p + Vec2{0.0f, -26.0f}, 13.0f, 14.0f, soul);
        r.line(p + Vec2{0.0f, -10.0f}, p + Vec2{0.0f, 16.0f}, 18.0f, soul);
        for (const float s : {-1.0f, 1.0f}) {
            r.line(p + Vec2{0.0f, -6.0f}, p + Vec2{s * 26.0f, -20.0f - 14.0f * gone}, 7.0f, soul);
            r.line(p + Vec2{0.0f, 16.0f}, p + Vec2{s * 9.0f, 42.0f}, 8.0f, soul);
        }
    }

    const Color light = b.index == 3 ? rgb(0xF0A6FF) : kFireHot;
    r.glow(c, R * (3.0f + 6.0f * t), light.alpha(saturate(1.0f - t * 1.4f)));
    for (float delay : {0.0f, 0.18f}) {
        const float w = saturate((t - delay) / 0.7f);
        if (w > 0.0f && w < 1.0f) r.ring(c, R * 5.0f * easeOutCubic(w), 22.0f * (1.0f - w) + 2.0f, kWhite.alpha(1.0f - w));
    }

    const float way = saturate((t - 0.35f) / (Boss::kGone - Boss::kBurst - 0.45f));
    if (way > 0.0f && way < 1.0f) {
        auto along = [&](float u) {
            u = saturate(u);
            u = u * u * (3.0f - 2.0f * u);
            return lerp(c, hero, u) - Vec2{0.0f, std::sin(u * kPi) * 180.0f};
        };
        for (int i = 6; i >= 1; --i) r.glow(along(way - i * 0.045f), 46.0f - i * 5.0f, light.alpha(0.5f - i * 0.06f));
        const Vec2 p = along(way);
        r.glow(p, 110.0f, light.alpha(0.85f));
        drawFlame(r, p + Vec2{0.0f, 20.0f}, 40.0f, time, b.index == 3 ? rgb(0xB45CE0) : kFire, kBone);
    }
}

// What leaks out of a hurt guardian: a few drops at first, then streams. One
// that reels has motes circling it, and one nearly spent gutters.
void bleed(Renderer& r, const Boss& b, Vec2 c, float floor, float time) {
    const float R = b.radius * kTile, wear = b.wear();
    const Color blood = rgb(kBossBlood[b.index]);
    const int drops = static_cast<int>(std::max(0.0f, wear - 0.08f) * 30.0f) + (b.stagger > 0.0f ? 16 : 0);
    for (int i = 0; i < drops; ++i) {
        const float t = std::fmod(time * (0.7f + (i % 4) * 0.12f) + i * 0.381f, 1.0f);
        Vec2 p = c + Vec2{std::sin(i * 12.9f) * R * 0.8f + std::sin(i * 3.1f) * R * 0.4f * t,
                          std::cos(i * 7.3f) * R * 0.5f + R * 1.8f * t * t};
        p.y = std::min(p.y, floor - 4.0f);
        const float size = (8.0f - (i % 3) * 1.5f) * (1.0f - t * 0.5f);
        r.ellipse(p, size * 0.7f, size, blood.alpha(0.95f * (1.0f - t * t)));
    }
    if (wear > 0.85f) {
        const float pulse = std::pow(0.5f + 0.5f * std::sin(time * 9.0f), 4.0f);
        r.glow(c, R * 2.2f, blood.alpha(0.4f * pulse));
    }
    if (b.stagger > 0.0f) {
        for (int i = 0; i < 5; ++i) {
            const float a = time * 5.0f + i * kTau / 5;
            const Vec2 p = c + Vec2{std::cos(a) * R, -R * 1.6f + std::sin(a) * R * 0.22f};
            r.glow(p, 18.0f, kWhite.alpha(0.7f));
            r.ellipse(p, 5.0f, 5.0f, kWhite);
        }
    }
}

}  // namespace

void body(Renderer& r, const Boss& b, Vec2 c, Vec2 hero, float floor, float time, Tint tint) {
    const float R = b.radius * kTile;
    const Vec2 look = normalize(hero - c);
    switch (b.index) {
        case 0: bramble(r, b, c, R, look, time, tint); break;
        case 1:
            for (int i = 0; i < b.decoyCount; ++i) {
                prism(r, b, px(b.decoys[i]), R, normalize(hero - px(b.decoys[i])), floor, time, tint, true);
            }
            prism(r, b, c, R, look, floor, time, tint, false);
            break;
        case 2: forge(r, b, c, R, look, time, tint); break;
        case 4: moth(r, b, c, R, look, time, tint); break;
        default: snuffer(r, b, c, hero, R, floor, time, tint); break;
    }
}

}  // namespace ember::guardians

namespace ember {

using namespace guardians;

void drawBoss(Renderer& r, const Boss& b, Vec2 heroAt, float floorAt, float time) {
    const Vec2 c = px(b.position), hero = px(heroAt);
    const float R = b.radius * kTile;
    if (b.fall >= Boss::kBurst) {
        burst(r, b, c, hero, floorAt * kTile, time);
        return;
    }
    r.push();
    if (b.state == 0 && b.index == 4) {  // the rest make their own entrance
        const float t = saturate(1.0f - b.timer / 1.8f);
        r.fade(t);
        r.scale(0.6f + 0.4f * easeOutCubic(t), c);
    }
    // Death throes: shaking harder, flickering faster, splitting with light.
    const float dying = saturate(b.fall / Boss::kBurst);
    Tint tint{b.flash > 0.0f, b.slow > 0.0f};
    Vec2 shudder{};
    if (b.beaten()) {
        tint.flash = std::fmod(b.fall * (6.0f + 10.0f * dying), 1.0f) < 0.3f;
        shudder = Vec2{std::sin(time * 83.0f), std::cos(time * 97.0f) * 0.6f} * (3.0f + 11.0f * dying);
    }
    if (!b.beaten()) {
        if (b.stagger > Boss::kStagger - 0.4f) {  // the blow that breaks it
            tint.flash = std::fmod(time * 12.0f, 1.0f) < 0.5f;
            shudder = Vec2{std::sin(time * 83.0f), std::cos(time * 97.0f)} * 8.0f;
        } else if (b.wear() > 0.85f) {
            shudder.x = std::sin(time * 47.0f) * 3.0f;
        }
    }
    body(r, b, c + shudder, hero, floorAt * kTile, b.beaten() ? time * 2.0f : time, tint);
    if (!b.beaten() && b.state != 0) bleed(r, b, c, floorAt * kTile, time);
    if (b.beaten()) {
        static constexpr uint32_t kLight[World::kBosses] = {0xD8FF8A, 0xC3D4FF, 0xFFC15A, 0xE9B8FF, 0xC9A8FF};
        const Color light = rgb(kLight[b.index]);
        r.glow(c, R * (1.0f + 2.0f * dying), light.alpha(0.7f * dying));
        const int rays = 3 + static_cast<int>(dying * 8.0f);
        for (int i = 0; i < rays; ++i) {  // splinters of light, each with a white core
            const float a = i * 2.39996f + time * 0.5f, reach = R * (1.0f + (i % 3) * 0.3f + 1.6f * dying);
            const Vec2 out = fromAngle(a), side{-out.y, out.x};
            for (const float part : {1.0f, 0.4f}) {
                const Vec2 ray[3] = {c + side * (R * 0.13f * part), c - side * (R * 0.13f * part),
                                     c + out * (reach * (0.6f + 0.4f * part))};
                r.polygon(ray, 3, (part > 0.5f ? light : kWhite).alpha(0.25f + 0.45f * dying));
            }
        }
    }
    r.pop();
}

}  // namespace ember
