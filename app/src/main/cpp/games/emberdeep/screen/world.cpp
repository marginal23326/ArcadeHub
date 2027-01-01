// Drawing the world, the hero and whatever flies beside them.
#include "games/emberdeep/screen/common.h"

using namespace screenparts;

void EmberScreen::drawHeroAndAllies(Renderer& r) {
    const Hero& hero = game_.hero();
    if (game_.dead()) return;
    const Vec2 feet = ember::px(hero.position);
    const Vec2 mid = ember::px(hero.center());
    r.light(mid, 230.0f, 230.0f, kFire.alpha(0.11f));

    ember::HeroPose pose;
    pose.facing = hero.facing;
    pose.grounded = hero.grounded;
    pose.run = run_;
    pose.squash = hero.slamming || hero.dashTime > 0.0f ? -0.25f : squash_;
    pose.flare = game_.charge() >= EmberGame::kPips;
    if (hero.wall != 0) pose.facing = -hero.wall;
    pose.rise = hero.velocity.y;
    pose.content = hero.healing > 0.0f || hero.recalling > 0.0f;
    pose.hurt = flash_ > 0.0f;
    pose.dashing = hero.dashTime > 0.0f;

    if (trailAlpha_ > 0.0f) {
        ember::HeroPose ghost = pose;
        ghost.ghost = true;
        for (int i = 4; i >= 1; --i) {
            ghost.opacity = trailAlpha_ * (0.35f - i * 0.06f);
            ember::drawHero(r, ember::px(trail_[i]), ghost, time_);
        }
    }
    // Blink while untouchable.
    pose.opacity = hero.invulnerable > 0.0f && std::fmod(time_, 0.14f) < 0.07f ? 0.35f : 1.0f;
    ember::drawWings(r, mid, wings_);
    if (hero.slamming) {  // falling like a meteor
        r.glow(feet, 100.0f, kFire.alpha(0.7f));
        for (int i = -1; i <= 1; ++i) {
            const float flicker = 26.0f * std::sin(time_ * 40.0f + i * 2.1f);
            const Vec2 from{feet.x + i * 24.0f, feet.y - 40.0f};
            const float length = (i == 0 ? 170.0f : 110.0f) + flicker;
            r.line(from, {from.x, from.y - length}, i == 0 ? 20.0f : 10.0f, kFire.alpha(0.6f));
            r.line(from, {from.x, from.y - length * 0.55f}, i == 0 ? 9.0f : 4.0f, kFireHot);
        }
    }
    ember::drawHero(r, feet, pose, time_);
    ember::drawGlider(r, feet, glide_, clampf(hero.velocity.x * 0.022f, -0.2f, 0.2f), time_);
    if (hero.slamming) r.arc({feet.x, feet.y - 22.0f}, 44.0f, 9.0f, 0.25f, kPi - 0.5f, kFireHot, true);
    // Over the head while the slam gathers strength: a down arrow in a filling ring.
    if (game_.has(kSlam) && !hero.slamming && game_.slamWait() > 0.0f) {
        const Vec2 at{feet.x, feet.y - 122.0f};
        r.ellipse(at, 19.0f, 19.0f, theme::kBackground.alpha(0.75f));
        r.arc(at, 16.0f, 5.0f, -kPi * 0.5f, kTau * (1.0f - game_.slamWait()), kFireHot, true);
        r.line({at.x - 6.0f, at.y - 3.0f}, {at.x, at.y + 4.0f}, 4.0f, theme::kTextDim);
        r.line({at.x + 6.0f, at.y - 3.0f}, {at.x, at.y + 4.0f}, 4.0f, theme::kTextDim);
    }

    if (game_.warded() > 0.0f) {
        const float fade = game_.warded() < 2.0f && std::fmod(time_, 0.3f) < 0.15f ? 0.35f : 1.0f;
        r.glow(mid, 80.0f, theme::kGold.alpha(0.3f * fade));
        r.ring(mid, 54.0f + std::sin(time_ * 5.0f) * 2.0f, 5.0f, theme::kGold.alpha(0.85f * fade));
    }
    const float channel = std::max(hero.healing, hero.recalling);
    if (channel > 0.0f) {
        r.arc(mid, 66.0f, 8.0f, -kPi * 0.5f, kTau * saturate(channel),
              hero.healing > 0.0f ? kThreat : kGlim, true);
    }
    for (int i = 0; i < game_.fireflyCount(); ++i) {
        const Vec2 p = mid + fromAngle(game_.orbit() + kTau * i / game_.fireflyCount()) *
                                 (EmberGame::kOrbitRadius * kTile);
        r.glow(p, 34.0f, kFireHot.alpha(0.7f));
        r.ellipse(p, 8.0f, 8.0f, kFireHot);
    }
}

void EmberScreen::drawWorld(Renderer& r) {
    if (growing_) {
        r.fillScreen(theme::kBackground);
        ember::drawFlame(r, {Renderer::kWidth * 0.5f, 520.0f}, 110.0f, time_, kFire, kFireHot);
        r.text(TextStyle::Heading, "Growing the mountain...", Renderer::kWidth * 0.5f, 640.0f, theme::kText,
               Align::Center);
        return;
    }
    if (phase_ == Phase::Ready) {
        drawTitle(r);
        return;
    }
    const ember::Biome& from = ember::biome(lastRegion_);
    const ember::Biome& to = ember::biome(region_);
    ember::drawBackdrop(r, camera_, from, to, regionBlend_, time_);

    Vec2 camera = camera_;
    if (shake_ > 0.0f) {
        camera.x += std::sin(time_ * 61.0f) * shake_ * 0.5f;
        camera.y += std::cos(time_ * 47.0f) * shake_ * 0.4f;
    }
    r.push();
    r.translate(-camera.x * kTile, -camera.y * kTile);
    ember::drawTiles(r, game_.world(), camera, game_.hero().position, time_, game_.embers());
    ember::drawFeatures(r, game_, camera, time_);

    auto visible = [&](Vec2 p, float margin) {
        return p.x > camera.x - margin && p.x < camera.x + kViewW + margin && p.y > camera.y - margin &&
               p.y < camera.y + kViewH + margin;
    };
    for (int i = 0; i < EmberGame::kPickups; ++i) {
        const Pickup& p = game_.pickups()[i];
        if (p.alive && visible(p.position, 1.0f)) ember::drawPickup(r, p, time_);
    }
    for (int i = 0; i < EmberGame::kEnemies; ++i) {
        const Enemy& e = game_.enemies()[i];
        if (e.alive && visible(e.position, 3.0f)) {
            ember::drawFoe(r, e, game_.world().region(static_cast<int>(e.home.x), static_cast<int>(e.home.y)), time_);
        }
    }
    if (game_.boss().active()) {
        const BossRoom& room = game_.world().boss(game_.boss().index);
        const float floor = static_cast<float>(room.y + World::kArenaH - 2);
        ember::drawBoss(r, game_.boss(), game_.hero().center(), floor, time_);
    }
    for (int i = 0; i < EmberGame::kHazards; ++i) ember::drawHazard(r, game_.hazards()[i], time_);
    for (int i = 0; i < EmberGame::kProjectiles; ++i) {
        const Projectile& p = game_.projectiles()[i];
        if (p.alive && visible(p.position, 2.0f)) ember::drawProjectile(r, p, time_);
    }
    drawHeroAndAllies(r);
    ember::drawUndergrowth(r, game_.world(), camera, game_.hero().position, time_);
    drawEffects(r);
    particles_.draw(r);
    r.pop();
    ember::drawForeground(r, camera, from, to, regionBlend_, time_);

    const Rect screen{-400.0f, -400.0f, Renderer::kWidth + 800.0f, Renderer::kHeight + 800.0f};
    if (game_.hushed() > 0.0f) r.rect(screen, rgb(0x3A6FB0).alpha(0.22f * saturate(game_.hushed() * 3.0f)));
    if (flash_ > 0.0f) r.rect(screen, kThreat.alpha(flash_));
}
