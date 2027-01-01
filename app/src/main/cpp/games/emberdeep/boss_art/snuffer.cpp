// The Snuffer: a winged dark under the iron hood that puts flames out.
#include "games/emberdeep/boss_art/common.h"

namespace ember::guardians {
namespace {

// A straight bone, `wa` and `wb` being its half widths at the ends, lit along both.
void limb(Renderer& r, Vec2 a, Vec2 b, float wa, float wb, Color fill, Color rim) {
    const Vec2 d = normalize(b - a), n{-d.y, d.x};
    r.line(a + n * wa, b + n * wb, 5.0f, rim);
    r.line(a - n * wa, b - n * wb, 5.0f, rim);
    const Vec2 quad[4] = {a + n * wa, b + n * wb, b - n * wb, a - n * wa};
    const Color colors[4] = {fill, fill, fill, fill};
    r.shadedQuad(quad, colors);
}

struct Reach {
    Vec2 elbow, wrist;  // of the right arm, in radii
};

// Where an arm goes for what it is doing; `side` is -1 for the left one.
Reach armPose(const Boss& b, float side) {
    if (b.stagger > 0.0f && !b.beaten()) return {{1.5f, 0.35f}, {1.25f, 1.25f}};  // hanging
    if (b.beaten()) return {{1.7f, -1.2f}, {1.9f, -2.0f}};
    if (b.state != 2) return {{1.72f, -0.36f}, {1.62f, 0.52f}};
    switch (b.pattern) {
        case 1:  // raised while the snuffer stalks, struck down as it drops
            if (b.step > 0 && b.timer <= 0.75f) return {{1.9f, -0.05f}, {2.3f, 0.8f}};
            return {{1.74f, -1.4f}, {1.08f, -2.24f}};
        case 2: return {{1.9f, -1.05f}, {2.6f, -1.55f}};  // flung wide, holding the chains
        case 3: {                                          // one claw, then the other
            if (side != (b.step % 2 ? 1.0f : -1.0f)) return {{1.75f, -0.7f}, {2.1f, -0.2f}};
            if (b.timer > 0.22f) return {{1.6f, -1.5f}, {1.5f, -2.25f}};
            return {{1.2f, 0.05f}, {0.2f, 0.7f}};
        }
        default: return {{1.5f, -0.2f}, {0.72f, -0.05f}};  // drawn in to drink the light
    }
}

// The lights put out: black everywhere but around the hero's own flame.
void darkness(Renderer& r, Vec2 hero, float dark, float time) {
    constexpr int kSides = 28;
    const float flicker = 1.0f + 0.04f * std::sin(time * 13.0f) + 0.03f * std::sin(time * 7.3f);
    const float reach[4] = {kTile * 1.8f * flicker, kTile * 3.4f * flicker, kTile * 5.6f, 2600.0f};
    const float shade[4] = {0.0f, 0.52f, 0.94f, 0.94f};
    Vec2 last = fromAngle(0.0f);
    for (int i = 1; i <= kSides; ++i) {
        const Vec2 next = fromAngle(kTau * i / kSides);
        for (int k = 0; k < 3; ++k) {
            const Vec2 quad[4] = {hero + last * reach[k], hero + last * reach[k + 1], hero + next * reach[k + 1],
                                  hero + next * reach[k]};
            const Color in = rgb(0x030106).alpha(shade[k] * dark), out = rgb(0x030106).alpha(shade[k + 1] * dark);
            const Color colors[4] = {in, out, out, in};
            r.shadedQuad(quad, colors);
        }
        last = next;
    }
    r.glow(hero, kTile * 2.2f, kFire.alpha(0.16f * dark * flicker));
}

}  // namespace

void snuffer(Renderer& r, const Boss& b, Vec2 c, Vec2 hero, float R, float floor, float time, Tint tint) {
    const Vec2 look = normalize(hero - c);
    // Arrival: darkness gathers, the eyes light, then the body and wings.
    const float arrive = b.state == 0 ? saturate(1.0f - b.timer / 1.8f) : 1.0f;
    const float body = saturate((arrive - 0.35f) / 0.4f);
    const bool reeling = b.stagger > 0.0f && !b.beaten(), roaring = b.roar > 0.0f && !b.beaten();
    const float spread = reeling ? 0.5f
                         : roaring ? 1.15f
                                   : 0.25f + 0.75f * easeOutCubic(saturate((arrive - 0.5f) / 0.45f));
    const float lidsOpen = reeling ? 0.18f : saturate((arrive - 0.18f) / 0.14f);
    const int phase = b.beaten() ? 2 : b.phase;
    const bool casting = b.state == 2 || b.beaten();

    // The arms move to their places rather than jump there.
    static Reach reach[2] = {{{1.72f, -0.36f}, {1.62f, 0.52f}}, {{1.72f, -0.36f}, {1.62f, 0.52f}}};
    static float seen = -10.0f;
    const float since = time - seen;
    for (int i = 0; i < 2; ++i) {
        const Reach goal = armPose(b, i * 2.0f - 1.0f);
        const float rate = b.state == 2 && b.pattern == 3 ? 24.0f : 11.0f;  // it lashes, rending
        const float blend = since < 0.0f || since > 0.25f ? 1.0f : 1.0f - std::exp(-rate * since);
        reach[i] = {lerp(reach[i].elbow, goal.elbow, blend), lerp(reach[i].wrist, goal.wrist, blend)};
    }
    seen = time;

    c.y += std::sin(time * 1.8f) * 6.0f;
    auto low = [&](Vec2 p) { return Vec2{p.x, std::min(p.y, floor - 3.0f)}; };  // it pools, never sinks
    auto at = [&](float x, float y) { return low(c + Vec2{x * R, y * R}); };

    // A hit only warms it: white, many times a second, would wash the shape out.
    if (!b.beaten()) {
        tint.strength = 0.2f;
        tint.glare = rgb(0xFF7A90);
    }
    const Color void_ = tint(0x06020A), flesh = tint(0x150920), rim = tint(0x9C44C0), dull = tint(0x57216F),
                bone = tint(0xD9CBB4), boneDim = tint(0x8C7A72), blood = tint(0xC21E45);
    const Color eye = rgb(0xFF2E55);

    // The light around it dies; what is left is red.
    r.glow(at(0.0f, -0.3f), R * 3.7f, rgb(0x020004).alpha(0.88f * saturate(arrive * 2.0f)));
    r.glow(at(0.0f, -1.0f), R * 2.3f, rgb(0xE0143C).alpha((0.2f + 0.07f * phase) * body));
    if (arrive < 1.0f) {  // darkness drawn in from all round
        for (int i = 0; i < 14; ++i) {
            const float t = std::fmod(time * 1.1f + i * 0.618f, 1.0f);
            const Vec2 way = fromAngle(i * 2.39996f);
            r.line(c + way * (R * (4.2f - 3.4f * t)), c + way * (R * (3.7f - 3.4f * t)), 5.0f + 7.0f * t,
                   rgb(0x050008).alpha(t * (1.0f - arrive)));
        }
    }

    r.push();
    r.fade(body);

    // Wings: ragged membranes on long fingers.
    const float beat = std::sin(time * (casting ? 3.1f : 1.5f));
    for (const float side : {-1.0f, 1.0f}) {
        const Vec2 root = at(side * 0.5f, -0.6f);
        auto wing = [&](float x, float y) { return low(lerp(root, c + Vec2{side * R * x, R * y}, spread)); };
        const Vec2 elbow = wing(1.5f, -1.78f - 0.1f * beat);
        const Vec2 tips[4] = {wing(3.3f, -2.0f - 0.26f * beat), wing(3.35f, -0.72f - 0.18f * beat),
                              wing(2.74f, 0.42f - 0.08f * beat), wing(1.68f, 1.14f)};
        const float broke = saturate((b.wear() - (side < 0.0f ? 0.3f : 0.62f)) * 4.0f);  // a wing gives way
        Vec2 bent[4] = {tips[0], tips[1], tips[2], tips[3]};
        bent[0] = lerp(bent[0], elbow + Vec2{side * R * 0.5f, R * 1.3f}, 0.75f * broke);
        bent[1] = lerp(bent[1], elbow + Vec2{side * R * 0.9f, R * 1.8f}, 0.5f * broke);
        Vec2 skinEdge[16];
        int n = 0;
        skinEdge[n++] = elbow;
        skinEdge[n++] = bent[0];
        for (int i = 0; i < 3; ++i) {  // torn between the fingers
            const Vec2 from = bent[i], to = bent[i + 1];
            skinEdge[n++] = lerp(root, lerp(from, to, 0.3f), 0.7f);
            skinEdge[n++] = lerp(root, lerp(from, to, 0.52f), 0.87f);
            skinEdge[n++] = lerp(root, lerp(from, to, 0.7f), 0.68f);
            skinEdge[n++] = to;
        }
        skinEdge[n++] = at(side * 0.5f, 0.62f);
        blob(r, root, skinEdge, n, void_, tint(0x23072C).alpha(0.97f));
        trace(r, skinEdge + 1, n - 1, 4.0f, rim, false);
        limb(r, root, elbow, R * 0.15f, R * 0.1f, flesh, rim);
        for (int i = 0; i < 4; ++i) {
            const Vec2 from = i < 3 ? elbow : root;
            limb(r, from, bent[i], R * 0.065f, R * 0.012f, flesh, dull);
            const Vec2 way = normalize(bent[i] - from), across{-way.y, way.x};
            const Vec2 talon[3] = {bent[i] - way * (R * 0.08f) + across * (R * 0.055f),
                                   low(bent[i] + way * (R * 0.2f) + Vec2{0.0f, R * 0.1f}),
                                   bent[i] - way * (R * 0.08f) - across * (R * 0.055f)};
            r.polygon(talon, 3, boneDim);
        }
        const Vec2 thumb[3] = {elbow + Vec2{-side * R * 0.08f, -R * 0.06f}, elbow + Vec2{side * R * 0.16f, -R * 0.44f},
                               elbow + Vec2{side * R * 0.14f, -R * 0.02f}};
        r.polygon(thumb, 3, boneDim);
        if (phase >= 2) {  // more of it wakes
            for (int i = 0; i < 3; ++i) {
                const Vec2 p = lerp(root, lerp(bent[i], bent[i + 1], 0.5f), 0.46f + 0.07f * i);
                const float cycle = std::fmod(time * 0.45f + i * 0.31f + (side > 0 ? 0.17f : 0.0f), 1.0f);
                const float open = saturate(std::min(cycle, 1.0f - cycle) * 9.0f);
                for (const float pair : {-1.0f, 1.0f}) {
                    evilEye(r, p + Vec2{pair * R * 0.19f, -R * 0.07f}, p + Vec2{pair * R * 0.04f, 0.0f}, open, look,
                            eye, 0.5f);
                }
            }
        }
    }

    // The shroud and body share one lit outline: outlines first, then the dark.
    struct Strand {
        Vec2 from, bend, end;
        float width;
    };
    Strand strands[11];
    for (int i = 0; i < 11; ++i) {
        const float u = (i - 5) / 5.0f, wave = std::sin(time * 2.2f + i * 1.9f);
        const float drop = (i % 2 ? 2.05f : 1.55f) - std::fabs(u) * 0.45f;
        strands[i] = {at(u * 0.6f, 0.3f), at(u * 0.9f - wave * 0.24f, 1.15f), at(u * 1.5f + wave * 0.2f, drop),
                      R * (0.4f - 0.08f * std::fabs(u))};
    }
    const Vec2 torso[19] = {at(-0.34f, -1.06f), at(0.34f, -1.06f), at(0.66f, -1.5f),  at(0.74f, -1.02f),
                            at(1.38f, -1.38f),  at(1.12f, -0.8f),  at(1.52f, -0.62f), at(1.02f, -0.34f),
                            at(0.86f, 0.3f),    at(0.62f, 0.86f),  at(0.0f, 1.08f),   at(-0.62f, 0.86f),
                            at(-0.86f, 0.3f),   at(-1.02f, -0.34f), at(-1.52f, -0.62f), at(-1.12f, -0.8f),
                            at(-1.38f, -1.38f), at(-0.74f, -1.02f), at(-0.66f, -1.5f)};
    for (const Strand& s : strands) curve(r, s.from, s.bend, s.end, s.width + 7.0f, 4.0f, dull);
    trace(r, torso, 19, 11.0f, rim);
    blob(r, at(0.0f, -0.3f), torso, 19, void_, flesh);
    for (const Strand& s : strands) curve(r, s.from, s.bend, s.end, s.width, 2.0f, flesh);
    for (const float side : {-1.0f, 1.0f}) {  // folds, and bone breaking through the shoulders
        curve(r, at(side * 0.5f, -0.98f), at(side * 1.06f, -0.5f), at(side * 0.66f, 0.62f), 6.0f, 2.0f, dull);
        curve(r, at(side * 0.86f, -0.86f), at(side * 1.0f, -0.6f), at(side * 0.74f, -0.22f), 5.0f, 2.0f, dull);
        const Vec2 tooth[3] = {at(side * 0.92f, -1.02f), at(side * 1.36f, -1.36f), at(side * 1.12f, -0.9f)};
        r.polygon(tooth, 3, boneDim);
    }

    // The cage of ribs, holding the fire it has taken.
    const Vec2 heart = at(0.0f, 0.34f);
    disc(r, heart, R * 0.5f, R * 0.52f, void_);
    r.glow(heart, R * (0.78f + 0.05f * std::sin(time * 5.0f)), rgb(0xFF4A20).alpha(0.62f));
    for (int i = 0; i < 3; ++i) {
        const Vec2 jitter{std::sin(time * 11.0f + i * 2.1f) * 3.0f, std::cos(time * 9.0f + i) * 2.0f};
        const float x = (i - 1) * R * 0.19f;
        drawFlame(r, heart + Vec2{x, R * (i == 1 ? 0.2f : 0.3f)} + jitter, R * (i == 1 ? 0.3f : 0.2f),
                  time + i * 1.3f, kFire, kFireHot);
    }
    for (int i = 0; i < 4; ++i) {
        const float y = 0.02f + i * 0.2f, wide = 0.62f - 0.07f * i - (i == 0 ? 0.04f : 0.0f);
        const float heave = std::sin(time * 3.0f) * 0.015f;
        for (const float side : {-1.0f, 1.0f}) {
            const Vec2 from = at(side * wide, y - 0.08f), bend = at(side * (0.4f + heave), y - 0.06f),
                       end = at(side * (0.07f + heave), y + 0.11f);
            curve(r, from, bend, end, R * 0.11f + 5.0f, 6.0f, void_);
            curve(r, from, bend, end, R * 0.11f, 2.0f, i % 2 ? boneDim : bone);
        }
    }
    for (int i = 0; i < 5; ++i) r.ellipse(at(0.0f, -0.04f + i * 0.2f), R * 0.06f, R * 0.075f, boneDim);

    // Arms.
    for (const float side : {-1.0f, 1.0f}) {
        const float sway = std::sin(time * 2.0f + side * 1.7f) * 0.07f;
        const Vec2 shoulder = at(side * 1.08f, -0.76f);
        const Reach& arm = reach[side > 0 ? 1 : 0];
        const Vec2 elbow = at(side * arm.elbow.x, arm.elbow.y + sway * 0.5f);
        const Vec2 wrist = at(side * arm.wrist.x, arm.wrist.y + sway);
        limb(r, shoulder, elbow, R * 0.2f, R * 0.095f, flesh, rim);
        for (int i = 1; i <= 3; ++i) {  // rags trailing from the arm
            const Vec2 p = lerp(shoulder, elbow, i * 0.25f);
            const Vec2 rag[3] = {p + Vec2{-R * 0.1f, 0.0f},
                                 low(p + Vec2{std::sin(time * 2.6f + i + side) * R * 0.08f, R * (0.56f - 0.08f * i)}),
                                 p + Vec2{R * 0.1f, 0.0f}};
            r.polygon(rag, 3, flesh);
        }
        limb(r, elbow, wrist, R * 0.13f, R * 0.08f, flesh, rim);
        const Vec2 spur[3] = {elbow + Vec2{-R * 0.09f, 0.0f}, elbow + Vec2{side * R * 0.34f, -R * 0.26f},
                              elbow + Vec2{R * 0.09f, 0.0f}};
        r.polygon(spur, 3, boneDim);
        disc(r, elbow, R * 0.13f, R * 0.13f, flesh);
        const Vec2 way = normalize(wrist - elbow);
        const float aim = std::atan2(way.y, way.x);
        const float flex = casting ? 0.14f : 0.28f + 0.07f * std::sin(time * 3.0f + side);
        for (int k = 0; k < 4; ++k) {  // long hooked claws
            const float angle = aim + (k - 1.5f) * (casting ? 0.52f : 0.4f);
            const Vec2 knuckle = low(wrist + fromAngle(angle) * (R * 0.4f));
            const float curl = angle + side * flex * 1.7f;
            const Vec2 out = fromAngle(curl), across{-out.y, out.x};
            const Vec2 tip = low(knuckle + out * (R * 0.6f));
            limb(r, wrist, knuckle, R * 0.075f, R * 0.055f, flesh, rim);
            const Vec2 claw[3] = {knuckle + across * (R * 0.085f), tip, knuckle - across * (R * 0.085f)};
            shape(r, claw, 3, bone);
            const Vec2 stain[3] = {lerp(claw[0], tip, 0.62f), tip, lerp(claw[2], tip, 0.62f)};
            r.polygon(stain, 3, blood);
        }
        disc(r, wrist, R * 0.17f, R * 0.17f, flesh);
        r.ellipse(wrist, R * 0.06f, R * 0.06f, blood);
    }

    // The maw under the hood.
    const float gape = reeling ? 0.5f : roaring ? 0.55f : casting ? 0.3f + 0.04f * std::sin(time * 17.0f) : 0.08f + 0.05f * std::sin(time * 2.4f);
    const float chin = -0.34f + gape;
    const Vec2 maw[8] = {at(-0.66f, -0.86f), at(0.0f, -0.92f),       at(0.66f, -0.86f), at(0.52f, -0.5f + gape),
                         at(0.22f, chin),    at(0.0f, chin + 0.06f), at(-0.22f, chin),  at(-0.52f, -0.5f + gape)};
    trace(r, maw, 8, 10.0f, void_);
    blob(r, at(0.0f, -0.6f), maw, 8, tint(0x5A0A22), void_);
    r.glow(at(0.0f, -0.56f + gape * 0.4f), R * (0.28f + gape * 0.6f), eye.alpha(0.45f));
    for (int i = 0; i < 9; ++i) {  // upper needles
        const float u = (i - 4) / 4.0f, x = u * 0.6f;
        const float drop = (i % 2 ? 0.17f : 0.3f) - std::fabs(u) * 0.04f;
        const Vec2 fang[3] = {at(x - 0.062f, -0.84f), at(x + u * 0.03f, -0.84f + drop), at(x + 0.062f, -0.84f)};
        r.polygon(fang, 3, bone);
    }
    const Vec2 jaw[7] = {at(-0.74f, -0.9f),  at(-0.58f, -0.5f + gape), at(-0.24f, chin + 0.04f),
                         at(0.0f, chin + 0.1f), at(0.24f, chin + 0.04f), at(0.58f, -0.5f + gape),
                         at(0.74f, -0.9f)};
    for (int i = 0; i < 8; ++i) {  // lower needles, standing on the jaw
        const int seg = 1 + i / 2;
        const Vec2 foot = lerp(jaw[seg], jaw[seg + 1], i % 2 ? 0.72f : 0.24f);
        const float tall = (i == 1 || i == 6 ? 0.3f : i % 3 == 0 ? 0.2f : 0.15f) * R;
        const Vec2 fang[3] = {foot + Vec2{-R * 0.052f, 0.0f}, foot + Vec2{0.0f, -tall}, foot + Vec2{R * 0.052f, 0.0f}};
        r.polygon(fang, 3, bone);
    }
    trace(r, jaw, 7, R * 0.14f, void_, false);
    trace(r, jaw, 7, R * 0.085f, boneDim, false);
    const Vec2 barb[3] = {at(-0.1f, chin + 0.1f), at(0.0f, chin + 0.34f), at(0.1f, chin + 0.1f)};
    r.polygon(barb, 3, boneDim);

    helm(r, reeling ? c + Vec2{0.0f, R * 0.3f} : c, R, reeling ? 0.45f : std::sin(time * 1.3f) * 0.035f, tint,
         saturate((b.wear() - 0.1f) * 1.8f), time, phase);
    if (phase >= 2 && !reeling) {  // and the last eye opens
        evilEye(r, c + Vec2{0.0f, -R * 1.9f}, c + Vec2{0.0f, -R * 1.44f}, 0.85f + 0.15f * std::sin(time * 4.0f), look,
                eye, 0.75f);
    }
    r.pop();

    // The eyes are lit before there is anything else to see.
    if (lidsOpen > 0.0f) {
        for (const float side : {-1.0f, 1.0f}) {
            evilEye(r, c + Vec2{side * R * 0.52f, -R * 1.24f}, c + Vec2{side * R * 0.07f, -R * 1.06f}, lidsOpen, look,
                    eye, 0.75f + 0.08f * phase);
        }
    }

    // It feeds: sparks are dragged out of the air into its ribs, and smoke rises off it.
    for (int i = 0; i < 10; ++i) {
        const float t = std::fmod(time * 0.55f + i * 0.1f, 1.0f);
        const Vec2 way = fromAngle(i * 2.39996f + t * 1.6f);
        const Vec2 p = low(heart + way * (R * 2.9f * (1.0f - t)));
        r.line(p, low(p + way * (R * 0.2f * (1.0f - t) + 4.0f)), 3.0f + 4.0f * t, kFire.alpha(t * body));
    }
    for (int i = 0; i < 8; ++i) {
        const float t = std::fmod(time * 0.42f + i * 0.125f, 1.0f), side = i % 2 ? 1.0f : -1.0f;
        const Vec2 p = c + Vec2{side * R * (0.9f + 0.5f * t + 0.1f * (i % 3)), R * (-0.5f - 1.8f * t)};
        const float size = R * 0.24f * (1.0f - t) + 5.0f;
        r.ellipse(p, size, size, rgb(0x0A0210).alpha(0.6f * (1.0f - t) * body));
    }
    if (arrive > 0.78f && arrive < 1.0f) {  // the roar
        const float w = (arrive - 0.78f) / 0.22f;
        r.ring(c, R * (1.0f + 4.0f * w), 18.0f * (1.0f - w) + 2.0f, eye.alpha(1.0f - w));
    }

    if (b.dark <= 0.0f || b.beaten()) return;
    darkness(r, hero, b.dark, time);
    // Only what burns in it can still be seen.
    for (const float side : {-1.0f, 1.0f}) {
        evilEye(r, c + Vec2{side * R * 0.52f, -R * 1.24f}, c + Vec2{side * R * 0.07f, -R * 1.06f}, 1.0f, look, eye,
                0.8f * b.dark);
    }
    if (phase >= 2) {
        evilEye(r, c + Vec2{0.0f, -R * 1.9f}, c + Vec2{0.0f, -R * 1.44f}, 0.9f, look, eye, 0.7f * b.dark);
    }
    r.glow(heart, R * 0.7f, rgb(0xFF4A20).alpha(0.4f * b.dark));
    if (b.state == 2 && b.step <= 1) {  // the hero's light dragged into its maw
        const Vec2 mouth = at(0.0f, -0.5f), way = hero - mouth;
        const Vec2 side = normalize(Vec2{-way.y, way.x});
        for (int i = 0; i < 16; ++i) {
            const float t = std::fmod(time * 1.3f + i * 0.0625f, 1.0f);
            const float bow = std::sin(t * kPi) * std::sin(i * 2.4f) * 110.0f;
            const Vec2 p = lerp(hero + Vec2{0.0f, -50.0f}, mouth, t) + side * bow;
            r.glow(p, 16.0f + 14.0f * (1.0f - t), kFire.alpha(0.7f * b.dark));
            r.ellipse(p, 4.0f, 4.0f, kFireHot.alpha(b.dark));
        }
    }
}

}  // namespace ember::guardians
