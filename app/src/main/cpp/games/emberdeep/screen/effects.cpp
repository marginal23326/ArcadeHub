// Short lived visual effects.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

namespace {

constexpr Color kFrost = rgb(0x9FE3FF);

}  // namespace

void EmberScreen::drawEffects(Renderer& r) {
    for (const Effect& e : effects_) {
        if (e.age >= e.life) continue;
        const float t = e.age / e.life, left = 1.0f - t;
        switch (e.cue) {
            case Cue::Slash: {
                const float reach = e.to.x;
                r.arc(e.at, reach * 0.8f, 16.0f * left + 3.0f, e.value - 1.1f + t * 0.5f, 1.8f,
                      kFireHot.alpha(left), true);
                r.arc(e.at, reach * 0.62f, 7.0f * left, e.value - 0.8f + t * 0.5f, 1.3f,
                      theme::kText.alpha(left), true);
                break;
            }
            case Cue::Zap: {
                Vec2 from = e.at;
                const Vec2 d = e.to - e.at;
                const Vec2 side = normalize({-d.y, d.x});
                for (int i = 1; i <= 4; ++i) {
                    const float jag = i == 4 ? 0.0f : ((i % 2) * 2 - 1) * 18.0f;
                    const Vec2 next = e.at + d * (i / 4.0f) + side * jag;
                    r.line(from, next, 6.0f, rgb(0xFFE45C).alpha(left));
                    from = next;
                }
                break;
            }
            case Cue::Frost:
                r.ring(e.at, e.value * easeOutCubic(t), 9.0f * left + 1.0f, kFrost.alpha(left));
                break;
            case Cue::Explode:
                r.glow(e.at, e.value * 1.3f, kFire.alpha(left * 0.9f));
                r.ring(e.at, e.value * easeOutCubic(t), 7.0f, kFireHot.alpha(left));
                break;
            case Cue::Slam: {
                const float reach = 190.0f * easeOutCubic(t);
                if (e.value != 0.0f) {  // a guardian's
                    r.ellipse(e.at, reach, 22.0f, theme::kText.alpha(0.4f * left));
                    break;
                }
                r.glow(e.at, 90.0f + reach, kFire.alpha(0.85f * left));
                r.glow(e.at, 110.0f, theme::kText.alpha(saturate(1.0f - t * 3.0f)));
                r.ellipse(e.at, reach * 1.1f, 26.0f, theme::kText.alpha(0.55f * left));
                r.arc(e.at, reach, 18.0f * left + 2.0f, kPi, kPi, kFireHot.alpha(left), true);
                // Fire bursts out of the ground in a wave to either side.
                for (float side : {-1.0f, 1.0f}) {
                    for (int i = 0; i < 4; ++i) {
                        const float local = saturate((t - i * 0.12f) / 0.55f);
                        if (local <= 0.0f || local >= 1.0f) continue;
                        const float x = e.at.x + side * (30.0f + i * 46.0f);
                        const float tall = (100.0f - i * 16.0f) * std::sin(local * kPi);
                        const Vec2 outer[3] = {{x - 18.0f, e.at.y}, {x + side * 14.0f, e.at.y - tall}, {x + 18.0f, e.at.y}};
                        const Vec2 inner[3] = {{x - 9.0f, e.at.y}, {x + side * 8.0f, e.at.y - tall * 0.6f}, {x + 9.0f, e.at.y}};
                        r.polygon(outer, 3, kFire);
                        r.polygon(inner, 3, kFireHot);
                    }
                }
                break;
            }
            case Cue::Flare:
                r.glow(e.at, 200.0f + 900.0f * easeOutCubic(t), kFireHot.alpha(left * 0.8f));
                r.ring(e.at, 1000.0f * easeOutCubic(t), 24.0f * left + 2.0f, theme::kText.alpha(left));
                break;
            case Cue::Lance: {
                const Vec2 end{e.at.x + e.value * 24.0f * kTile, e.at.y};
                r.line(e.at, end, 110.0f * left, kFire.alpha(0.45f * left));
                r.line(e.at, end, 56.0f * left, kFireHot);
                r.line(e.at, end, 20.0f * left, theme::kText);
                break;
            }
            default: break;
        }
    }
}
