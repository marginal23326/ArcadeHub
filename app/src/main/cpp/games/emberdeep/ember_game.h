#pragma once

#include <vector>

#include <cmath>
#include <cstdint>

#include "audio/sound_list.h"
#include "core/math.h"
#include "core/rng.h"
#include "games/emberdeep/ember_world.h"
#include "storage/save_data.h"

// Rules of Emberdeep. Distances are in tiles, y downwards. The hero's position
// is the point between its feet; everything else uses its centre.

enum Ability : uint8_t { kSlam = 1, kDash = 2, kWings = 4, kClaws = 8, kGlide = 16 };

struct RelicInfo {
    const char* name;
    const char* text;
};
const RelicInfo& relicInfo(Relic relic);

enum class Perk : uint8_t {
    Blade, Bolt, Fireflies, Frost, Chain, Bombs,  // weapons, in this order
    Heart, Might, Haste, Magnet, Swift, Kindle,
    Mend,  // offered only when little else is left
    Count
};
constexpr int kWeapons = 6;

struct PerkInfo {
    const char* name;
    const char* text;
    int max;
};
const PerkInfo& perkInfo(Perk perk);

// Powers cast from the number keys, in hotbar order. Mend, Flare and Recall are
// known from the start; the rest wait in shrines.
enum class Art : uint8_t { Mend, Flare, Ward, Hush, Lance, Recall, Count };

struct ArtInfo {
    const char* name;
    const char* text;
    int cost;  // focus pips
};
const ArtInfo& artInfo(Art art);

enum class Shot : uint8_t { Bolt, Bomb, Spit, Seed, Shard, Anvil, Feather };

enum class HazardKind : uint8_t {
    Root,   // bursts from the floor under a warning
    Vine,   // a line sweeping across the room at one height
    Beam,   // a ray turning around a point
    Wave,   // runs along the floor
    Pool,   // burning ground
    Blast,  // a circle that goes off after its warning
    Spore,  // a cloud from a pod in the moss
    Shard,  // a crystal falling
    Geyser, // a spout of fire from the forge floor
    Snap,   // a flytrap that hatches on the floor and claps shut
    // The Snuffer's own.
    Snuff,   // a great snuffer that stalks the hero, then drops
    Smoke,   // what rolls out from under it along the floor
    Lantern, // a dead lantern swinging on its chain
    Rend,    // a claw's gash across the room
    Maw,     // jaws that shut on a spot in the dark
    // The Gale Moth's.
    Arc,     // lightning from `position`, `size` long at `angle`
    // The Prism Warden's.
    Splinter, // a crystal talon: hangs in the air, flies along `angle`, sticks fast
    Spire,    // crystal bursting out of the floor, `speed` tiles tall
    // The Forge Colossus's.
    Cog,     // a saw torn from its shoulder, rolling along the floor
    Breath,  // a tongue of fire from its maw, lashing out along the floor
};

enum class Cue : uint8_t {
    Jump, Land, Dash, Slam, Slash, Shoot, Zap, Frost, Explode, Hit, Kill, Hurt, Heal, Flare,
    Glim, Recover, Death, Respawn, Lantern, Chest, Ability, Break, Choice, BossStart, BossDown, BossBurst,
    SealOpen, Sealed, Victory, Ward, WardBreak, Hush, Lance, Recall, Denied,
    Relic,      // value: which one
    MapFound,   // value: the land
    MapShort,   // not enough gems to buy it
    Wick,       // value: how many are safe now
    Waystone,   // a bell first rung
    Lever, Secret,
    Trial,      // value: 0 it starts, 1 another wave, 2 won
    Bounce, Splash, Travel,
    Stagger,    // value: which guardian reels
    Sound,  // nothing to see, only to hear
};

struct Event {
    Cue cue;
    Vec2 at;
    Vec2 to;            // Zap
    float value = 0.0f; // angle, radius, ability bit, boss index, sound or variant
};

struct Events {
    static constexpr int kMax = 48;
    Event list[kMax];
    int count = 0;
    void add(Cue cue, Vec2 at, float value = 0.0f, Vec2 to = {}) {
        if (count < kMax) list[count++] = {cue, at, to, value};
    }
    void sound(Sfx id, Vec2 at) { add(Cue::Sound, at, static_cast<float>(id)); }
};

struct Hero {
    static constexpr float kWidth = 0.7f;
    static constexpr float kHeight = 1.3f;

    Vec2 position;
    Vec2 velocity;
    int facing = 1;
    bool grounded = false;
    int wall = 0;          // clinging to the wall on this side
    float dashTime = 0.0f;
    float invulnerable = 0.0f;
    float healing = 0.0f;  // progress of a focus heal, 0 when not healing
    float recalling = 0.0f;  // progress of a warp home
    bool slamming = false;
    int hp = 5;

    Vec2 center() const { return {position.x, position.y - kHeight * 0.5f}; }
};

struct Enemy {
    Vec2 position, velocity, home, aim;
    float hp = 0, maxHp = 0;
    float timer = 0;
    float flash = 0;   // lit up after a hit
    float slow = 0;    // seconds of frost left
    float shield = 0;  // seconds before a firefly can hit again
    bool dived = false;  // already struck by the slam in progress
    Foe foe = Foe::Crawler;
    int state = 0;
    int facing = 1;
    int chunk = 0, index = 0;  // where it came from
    bool alive = false, elite = false, grounded = false;

    float halfW() const;
    float halfH() const;
};

struct Projectile {
    Vec2 position, velocity;
    float life = 0, radius = 0.2f, damage = 0;
    Shot kind = Shot::Bolt;
    bool alive = false, hostile = false, falls = false;
};

struct Hazard {
    HazardKind kind = HazardKind::Blast;
    Vec2 position;
    float angle = 0, speed = 0;  // beam turn rate, or travel speed
    float size = 1;              // half width, length or radius
    float warn = 0, life = 0;    // warning time, then active time
    float age = 0;
    bool alive = false;
    Sfx cry = Sfx::Count;        // heard when the warning ends

    bool active() const { return alive && age >= warn; }

    // Snuff: it hangs this high while it stalks, stops this long before it
    // drops, and takes this long to reach the floor.
    static constexpr float kSnuffHang = 9.0f, kSnuffLock = 0.35f, kSnuffFall = 0.14f;
    static constexpr float kSnuffTall = 3.4f;
    // Rend: a curved cut, `size` from its middle to either end along `angle`,
    // bowed `speed` tiles to one side. It only bites for its first moment.
    static constexpr float kRendBite = 0.14f;
    float bow(float u) const { return speed * (1.0f - u * u); }  // u: -1 to 1 along it
    // Breath: it leaves `position`, the maw, and touches the floor `angle` below
    // at a point that races away to the side `speed` is signed to.
    static constexpr float kBreathNear = 1.6f, kBreathFar = 12.5f;
    Vec2 breathTip() const {
        const float u = saturate(life > 0.0f ? (age - warn) / life : 0.0f);
        const float out = kBreathNear + (kBreathFar - kBreathNear) * u;
        return position + Vec2{speed < 0.0f ? -out : out, angle};
    }
    static constexpr float kCogRadius = 0.62f;
    // Splinter: `position` is its point, `size` its length, `speed` is 0 once it
    // has stuck. The longer ones are the Warden's own talons.
    static constexpr float kTalon = 2.0f, kSpear = 1.5f, kStuck = 0.6f;
    // Snuff: how far above `position` its rim is.
    float lift() const {
        const float down = age <= warn ? 0.0f : (age - warn) / kSnuffFall;
        return kSnuffHang * (down >= 1.0f ? 0.0f : 1.0f - down * down);
    }
    // Lantern: `position` is where the chain hangs from, `size` its length,
    // `angle` the widest swing (its sign the side it starts on), `speed` the pace.
    Vec2 lantern() const {
        const float a = angle * std::cos(speed * (age > warn ? age - warn : 0.0f));
        return position + Vec2{std::sin(a), std::cos(a)} * size;
    }
};

struct Pickup {
    Vec2 position, velocity;
    int value = 0;
    float age = 0;
    bool heart = false, alive = false;
};

struct Boss {
    Vec2 position, velocity, anchor;
    Vec2 decoys[2];
    float hp = 0, maxHp = 0;
    float timer = 0, flash = 0, slow = 0, shield = 0;
    float radius = 1.5f;
    int index = -1;  // -1 when no fight is on
    int state = 0, pattern = 0, step = 0, phase = 0;
    int decoyCount = 0;
    float dark = 0;  // how far the Snuffer has put the lights out, 0 to 1

    // The Prism Warden's posture.
    float gape = 0;               // its husk split open round the great eye, 0 to 1
    float splay = 0;              // hands: raised and spread above 0, clasped below
    float lean = 0;               // tipping into a rush, -1 to 1
    float talons[2] = {1, 1};     // how far each hand's talons have grown back

    // The Forge Colossus's posture, eased so that it moves like a heavy machine.
    float jaw = 0;            // its maw, 0 shut to 1 gaping
    float heft = 0;           // the hammer raised overhead
    float strike = 0;         // the hammer driven into the floor
    float crouch = 0;         // pistons: below 0 stretched, above 0 squatting
    float aim = 1;            // the side the hammer falls on, -1 to 1
    float grip = 0;           // the claw raised and its magnet awake
    float recoil = 0;         // its stacks have just fired
    float roar = 0;           // seconds left of a wounded bellow (the Warden's too)
    float cog[2] = {1, 1};    // how far each shoulder saw has grown back
    int roared = 0;           // the last phase it bellowed at

    // Where the eye in the Gale Moth's wing sits; `side` is -1 or 1.
    Vec2 wingEye(float side) const { return position + Vec2{side * 2.2f, -1.2f} * radius; }

    // Seconds since the killing blow. The guardian convulses, bursts at kBurst,
    // and at kGone the room opens and whatever it left is announced.
    static constexpr float kBurst = 1.8f, kGone = 3.4f;
    float fall = 0;

    // No bar shows a guardian's health: its body does. Each time it loses a
    // third it reels, open to attack, and wounds gather on it in between.
    static constexpr float kStagger = 2.6f;
    float stagger = 0;  // seconds left reeling
    int broken = 0;     // the last phase it reeled at
    float wear() const { return maxHp > 0.0f ? clampf(1.0f - hp / maxHp, 0.0f, 1.0f) : 0.0f; }

    // The Matron's bite: her head coils back, shoots out to `anchor`, holds on
    // and draws in again. Each bite is five steps.
    static constexpr float kNeck = 0.75f;  // how high the head sits, in radii
    static constexpr float kLungeAim = 0.8f, kLungeOut = 0.16f, kLungeHold = 0.4f, kLungeBack = 0.4f;
    float lunge() const;  // how far the head is out, 0 to 1
    Vec2 lungeHead() const;

    bool active() const { return index >= 0; }
    bool beaten() const { return active() && fall > 0.0f; }
    bool fighting() const { return active() && fall <= 0.0f; }

    // What can be hit: a rounded box fitted to the drawn body. Vines, blades,
    // claws and horns reach past it and are only for show.
    Vec2 middle() const;
    Vec2 half() const;
    // How far `p` is from the body, grown by `reach`; zero or less is touching.
    float gap(Vec2 p, Vec2 reach = {}) const;
};

struct Shade {
    Vec2 position;
    int glim = 0;  // 0 when there is nothing to recover
};

class EmberGame {
public:
    static constexpr int kEnemies = 48;
    static constexpr int kProjectiles = 96;
    static constexpr int kHazards = 40;
    static constexpr int kPickups = 64;
    static constexpr int kPips = 3;  // focus charge for healing and the Flare
    static constexpr int kMapCost = 150;  // gems, paid to a mapmaker for their land

    static const char* bossName(int index);

    // --- A run -----------------------------------------------------------
    void newRun(uint32_t seed);
    bool load(const SaveData& save);  // false when there is no run to continue
    // Growing a world is slow, so a caller may do it ahead, off the game thread:
    // newRun() and load() take an adopted world in place of growing their own.
    static uint32_t savedSeed(const SaveData& save);
    static uint32_t worldSeed(uint32_t seed) { return seed ? seed : 1; }  // what a run grows from
    bool hasGrown(uint32_t seed) const { return worldSeed(seed) == grownSeed_; }
    void adopt(uint32_t seed, World&& grown);  // grown from worldSeed(seed)
    void store(SaveData& save) const;
    static bool hasSave(const SaveData& save);
    static void clearSave(SaveData& save);

    // --- Input ------------------------------------------------------------
    // `direction` is -1, 0 or 1: the walk buttons held right now.
    void update(float dt, int direction, bool downHeld, bool jumpHeld = false);
    void press(int direction);  // a walk button went down (double tap dashes)
    void jump();
    void leap(int direction);   // a jump to one side in a single press
    void down();                // slam, drop through, or rest at a lantern
    void dash();
    void cast(Art art);
    bool owns(Art art) const;
    bool canCast(Art art) const;  // owned, affordable and useful right now

    // --- Upgrade choices; the game holds still while one is open ----------
    bool choosing() const { return choiceCount_ > 0; }
    int choiceCount() const { return choiceCount_; }
    Perk choice(int i) const { return choices_[i]; }
    void choose(int i);
    int kindleCost() const { return 40 + 30 * bought_; }
    bool canUpgrade() const;  // some perk is not at its top level
    bool atLantern() const { return nearLantern_ >= 0; }
    bool atMapmaker() const { return nearMapmaker_ >= 0; }  // one with a map still to sell
    // The bells ring the hero from one to another.
    int atWaystone() const { return nearWaystone_; }  // -1 when not at one
    bool waystoneLit(int i) const { return (waystones_ >> i) & 1u; }
    int waystonesLit() const;
    void travel(int waystone);

    // --- State --------------------------------------------------------------
    const World& world() const { return world_; }
    const Hero& hero() const { return hero_; }
    const Enemy* enemies() const { return enemies_; }
    const Projectile* projectiles() const { return projectiles_; }
    const Hazard* hazards() const { return hazards_; }
    // Seconds until the vent can go off again; 0 while it is ready.
    float ventWait(int i) const { return ventWait_[i]; }
    const Pickup* pickups() const { return pickups_; }
    const Boss& boss() const { return boss_; }
    const Shade& shade() const { return shade_; }
    Events& events() { return events_; }

    uint8_t abilities() const { return abilities_; }
    // A slam has to gather strength again before the next one in mid air.
    static constexpr float kSlamCool = 2.5f;
    float slamWait() const { return slamWait_ / kSlamCool; }  // 1 just used, 0 ready
    float slamDamage() const;  // to a creature caught by it
    bool has(Ability a) const { return (abilities_ & a) != 0; }
    int level(Perk perk) const { return levels_[static_cast<int>(perk)]; }
    int maxHp() const { return 5 + level(Perk::Heart) + vigor_; }
    float charge() const { return charge_; }  // in pips
    int glim() const { return glim_; }
    int embers() const;
    bool has(Relic relic) const { return (relics_ >> static_cast<int>(relic)) & 1u; }
    int wicks() const { return wicks_; }
    bool mapped(int region) const { return (mapped_ >> region) & 1u; }
    bool leverPulled(int i) const { return (levers_ >> i) & 1u; }
    bool secretFound(int i) const { return (secrets_ >> i) & 1u; }
    bool trialDone(int i) const { return (trials_ >> i) & 1u; }
    int activeTrial() const { return trial_; }  // -1 when none
    bool swimming() const { return wet_; }
    // Falling slowly, held up by the moth wing.
    bool gliding() const {
        return has(kGlide) && jumpHeld_ && !hero_.grounded && !hero_.slamming && !wet_ && hero_.wall == 0 &&
               hero_.dashTime <= 0.0f && hero_.velocity.y > 0.5f && !dead();
    }
    float time() const { return time_; }
    int deaths() const { return deaths_; }
    bool dead() const { return deadTime_ > 0.0f; }
    // Seconds of shield left; the shell's waits until something strikes it.
    float warded() const { return ward_ > 0.0f ? ward_ : has(Relic::Shell) && shellWait_ <= 0.0f ? 99.0f : 0.0f; }
    float hushed() const { return hush_; }   // seconds time stays stopped
    bool won() const { return won_; }
    bool chestOpen(int i) const { return (chests_ >> i) & 1u; }
    bool lanternLit(int i) const { return (lit_ >> i) & 1u; }
    int checkpoint() const { return checkpoint_; }
    bool bossDown(int i) const { return (bosses_ >> i) & 1u; }
    bool seen(int chunk) const { return (seen_[chunk / 30] >> (chunk % 30)) & 1; }
    // Drawn on the map: explored, or bought from the mapmaker.
    bool charted(int chunk) const {
        const int room = world_.roomOf(chunk);
        return seen(chunk) || (room >= 0 && mapped(world_.rooms()[room].region));
    }
    float orbit() const { return orbit_; }
    int fireflyCount() const { return level(Perk::Fireflies) ? 1 + level(Perk::Fireflies) : 0; }
    static constexpr float kOrbitRadius = 1.9f;

    // --- Test support -------------------------------------------------------
    // Movement only: no creatures, hazards, chests or boss rooms.
    void setPeaceful(bool peaceful) { peaceful_ = peaceful; }
    void place(Vec2 feet, uint8_t abilities);
    void openCracks();
    void openSeal();
    void giveEverything();
    void hurtHero(int damage) { hurt(damage, hero_.center()); }
    World& editWorld() { return world_; }

private:
    void resetRun(uint32_t seed);
    void updateHero(float dt, int direction, bool downHeld);
    void moveHero(float dt);
    bool blocksHero(Tile tile) const;
    bool boxBlocked(float left, float top, float right, float bottom) const;
    void startJump();
    void hurt(int damage, Vec2 from);
    void heal();
    void flare();
    void lance();
    void updateRecall(float dt, int direction);
    void die();
    void respawn();
    void touchThings();
    void touchSites();
    void startTrial(int index);
    void spawnWave();
    void updateTrial(float dt);
    void endTrial(bool won);
    void markSeen(Vec2 at);
    float inRock(float x, float y) const;
    void breakAround(int tx, int ty, int radius);
    void breakCrack(int crack);

    void activateFoes();
    void resetFoes();
    void reinforce(Spawn spawn, int chunk);
    void spawnFoe(const Spawn& spawn, int chunk, int index);
    void updateFoes(float dt);
    bool moveFoe(Enemy& e, float dt);  // true when it ran into a wall
    bool shiftFoe(Enemy& e, float dx);  // sideways; true when a wall stopped it
    void damageFoe(Enemy& e, float damage, Vec2 from);
    void damageBoss(float damage);
    void updateWeapons(float dt);
    bool nearestTarget(Vec2 from, float range, bool sight, Vec2& out, int skip = -1) const;
    bool lineOfSight(Vec2 a, Vec2 b) const;
    float might() const { return 1.0f + 0.2f * level(Perk::Might); }
    float cooldown(float base) const { return base / (1.0f + 0.15f * level(Perk::Haste)); }
    Projectile* shoot(Shot kind, Vec2 from, Vec2 velocity, float damage, bool hostile, float life);
    void updateProjectiles(float dt);
    void explode(Vec2 at, float radius, float damage);
    Hazard* addHazard(HazardKind kind, Vec2 at, float warn, float life, float size);
    void updateHazards(float dt);
    void liftSnuffer(Vec2 at, float size);
    void resetVents();
    void updateVents(float dt);
    void updatePickups(float dt);
    void drop(Vec2 at, int glim, bool heart);
    void gainCharge(float pips);

    void offerPerks();
    void apply(Perk perk);

    // Bosses, in ember_boss.cpp.
    void checkBossRooms();
    void startBoss(int index);
    void updateBoss(float dt);
    void fellBoss();    // the killing blow
    void staggerBoss();
    void reelBoss(float dt);
    void updateFall(float dt);
    void finishBoss();
    void resetBoss();
    void bossMoth(float dt);
    void bossBramble(float dt);
    void bossPrism(float dt);
    void stickSplinter(Hazard& h);
    void bossForge(float dt);
    void bossSnuffer(float dt);
    float arenaFloor() const;

    World world_;
    World grown_;  // the last world as grown, so that continuing it costs nothing
    uint32_t grownSeed_ = 0;
    Rng rng_;
    Events events_;
    Hero hero_;
    Enemy enemies_[kEnemies];
    Projectile projectiles_[kProjectiles];
    Hazard hazards_[kHazards];
    std::vector<float> ventWait_;
    Pickup pickups_[kPickups];
    Boss boss_;
    Shade shade_;

    // Movement bookkeeping.
    int carry_ = 0;           // direction kept while airborne
    int lastDirection_ = 0;
    float sinceDirection_ = 1.0f, sinceJump_ = 1.0f;
    bool leaping_ = false;
    int tapDirection_ = 0;
    float sinceTap_ = 1.0f, sinceDown_ = 1.0f;
    float coyote_ = 0.0f, buffer_ = 0.0f, dropTime_ = 0.0f, dashCool_ = 0.0f, kick_ = 0.0f;
    float hurtLock_ = 0.0f, downHeld_ = 0.0f, spikeWait_ = 0.0f;
    float slamWait_ = 0.0f;
    bool airJump_ = false, airDash_ = false;
    Vec2 safe_;               // last solid ground, for spikes and the shade

    // Progress.
    uint32_t seed_ = 1;
    uint8_t abilities_ = 0;
    uint8_t levels_[static_cast<int>(Perk::Count)] = {};
    int vigor_ = 0;
    int glim_ = 0, bought_ = 0, deaths_ = 0, pending_ = 0;
    float charge_ = 0.0f, time_ = 0.0f;
    uint64_t chests_ = 0, broken_ = 0;
    uint32_t lit_ = 0, bosses_ = 0;
    uint32_t seen_[8] = {};
    uint32_t relics_ = 0, waystones_ = 0, mapped_ = 0, levers_ = 0, secrets_ = 0, trials_ = 0;
    int wicks_ = 0, nearWaystone_ = -1, nearMapmaker_ = -1;
    int trial_ = -1, wave_ = 0;
    float waveWait_ = 0.0f, shellWait_ = 0.0f, gust_ = 0.0f, gustTime_ = 0.0f;
    bool wet_ = false, jumpHeld_ = false;
    float waveAge_ = 0.0f;
    std::vector<Tile> shut_;  // what the trial's doors replaced
    int checkpoint_ = 0;
    int nearLantern_ = -1;
    bool sealOpen_ = false, won_ = false, peaceful_ = false;
    float deadTime_ = 0.0f, sealedWait_ = 0.0f;
    float ward_ = 0.0f, hush_ = 0.0f, lanceWait_ = 0.0f;
    uint8_t arts_ = 0;  // shrine powers found, one bit per Art

    // Weapons.
    float weaponWait_[kWeapons] = {};
    float orbit_ = 0.0f;

    Perk choices_[3] = {};
    int choiceCount_ = 0;

    uint8_t killed_[World::kChunks] = {};  // spawn bits, until the next rest
    bool active_[World::kChunks] = {};
};
