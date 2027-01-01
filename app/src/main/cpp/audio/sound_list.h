#pragma once

// Every sound the app ships, as X(name, asset path). The ids and the loader are
// generated from these lists; tools/bake_sounds.py checks its output against
// them. Game rules may include this to name a sound without touching audio.

#define ARCADEHUB_SOUNDS(X) \
    X(Select, "sfx/select.wav") \
    X(Error, "sfx/error.wav") \
    X(Place, "sfx/place.wav") \
    X(Perfect, "sfx/perfect.wav") \
    X(Swoosh, "sfx/swoosh.wav") \
    X(Attach, "sfx/attach.wav") \
    X(Pop, "sfx/pop.wav") \
    X(GameOver1, "sfx/gameover1.wav") \
    X(GameOver2, "sfx/gameover2.wav") \
    X(GameOver3, "sfx/gameover3.wav") \
    X(GameOver4, "sfx/gameover4.wav") \
    X(EchoShatter, "sfx/arcade/echo_shatter.wav") \
    X(EchoFall, "sfx/arcade/echo_fall.wav") \
    X(OrbitNova, "sfx/arcade/orbit_nova.wav") \
    X(OrbitSwallow, "sfx/arcade/orbit_swallow.wav") \
    X(OrbitLost, "sfx/arcade/orbit_lost.wav") \
    X(EmberStep1, "sfx/ember/step1.wav") \
    X(EmberStep2, "sfx/ember/step2.wav") \
    X(EmberStep3, "sfx/ember/step3.wav") \
    X(EmberJump, "sfx/ember/jump.wav") \
    X(EmberWingbeat, "sfx/ember/wingbeat.wav") \
    X(EmberLand, "sfx/ember/land.wav") \
    X(EmberSlide, "sfx/ember/slide.wav") \
    X(EmberDrop, "sfx/ember/drop.wav") \
    X(EmberDash, "sfx/ember/dash.wav") \
    X(EmberDive, "sfx/ember/dive.wav") \
    X(EmberSlam, "sfx/ember/slam.wav") \
    X(EmberHurt, "sfx/ember/hurt.wav") \
    X(EmberDeath, "sfx/ember/death.wav") \
    X(EmberRespawn, "sfx/ember/respawn.wav") \
    X(EmberHealCharge, "sfx/ember/heal_charge.wav") \
    X(EmberHeal, "sfx/ember/heal.wav") \
    X(EmberRecallCharge, "sfx/ember/recall_charge.wav") \
    X(EmberRecall, "sfx/ember/recall.wav") \
    X(EmberSlash, "sfx/ember/slash.wav") \
    X(EmberBolt, "sfx/ember/bolt.wav") \
    X(EmberFirefly, "sfx/ember/firefly.wav") \
    X(EmberFrost, "sfx/ember/frost.wav") \
    X(EmberZap, "sfx/ember/zap.wav") \
    X(EmberBombThrow, "sfx/ember/bomb_throw.wav") \
    X(EmberExplosion, "sfx/ember/explosion.wav") \
    X(EmberFlare, "sfx/ember/flare.wav") \
    X(EmberWard, "sfx/ember/ward.wav") \
    X(EmberWardBreak, "sfx/ember/ward_break.wav") \
    X(EmberHush, "sfx/ember/hush.wav") \
    X(EmberHushEnd, "sfx/ember/hush_end.wav") \
    X(EmberLance, "sfx/ember/lance.wav") \
    X(EmberDenied, "sfx/ember/denied.wav") \
    X(EmberHit, "sfx/ember/hit.wav") \
    X(EmberSkitter, "sfx/ember/skitter.wav") \
    X(EmberHop, "sfx/ember/hop.wav") \
    X(EmberSwoop, "sfx/ember/swoop.wav") \
    X(EmberSpit, "sfx/ember/spit.wav") \
    X(EmberSplat, "sfx/ember/splat.wav") \
    X(EmberGrowl, "sfx/ember/growl.wav") \
    X(EmberRush, "sfx/ember/rush.wav") \
    X(EmberWisp, "sfx/ember/wisp.wav") \
    X(EmberDieBug, "sfx/ember/die_bug.wav") \
    X(EmberDieFlyer, "sfx/ember/die_flyer.wav") \
    X(EmberDiePlant, "sfx/ember/die_plant.wav") \
    X(EmberDieWisp, "sfx/ember/die_wisp.wav") \
    X(EmberDieElite, "sfx/ember/die_elite.wav") \
    X(EmberRoarBramble, "sfx/ember/roar_bramble.wav") \
    X(EmberRoarPrism, "sfx/ember/roar_prism.wav") \
    X(EmberRoarForge, "sfx/ember/roar_forge.wav") \
    X(EmberRoarSnuffer, "sfx/ember/roar_snuffer.wav") \
    X(EmberBossHit, "sfx/ember/boss_hit.wav") \
    X(EmberBossDie, "sfx/ember/boss_die.wav") \
    X(EmberRumble, "sfx/ember/rumble.wav") \
    X(EmberRoot, "sfx/ember/root.wav") \
    X(EmberWhipWarn, "sfx/ember/whip_warn.wav") \
    X(EmberWhip, "sfx/ember/whip.wav") \
    X(EmberPod, "sfx/ember/pod.wav") \
    X(EmberPodBurst, "sfx/ember/pod_burst.wav") \
    X(EmberBeamCharge, "sfx/ember/beam_charge.wav") \
    X(EmberBeam, "sfx/ember/beam.wav") \
    X(EmberCrystalWarn, "sfx/ember/crystal_warn.wav") \
    X(EmberCrystalHit, "sfx/ember/crystal_hit.wav") \
    X(EmberShard, "sfx/ember/shard.wav") \
    X(EmberMirror, "sfx/ember/mirror.wav") \
    X(EmberSweep, "sfx/ember/sweep.wav") \
    X(EmberLeap, "sfx/ember/leap.wav") \
    X(EmberQuake, "sfx/ember/quake.wav") \
    X(EmberFireWave, "sfx/ember/fire_wave.wav") \
    X(EmberAnvil, "sfx/ember/anvil.wav") \
    X(EmberSizzle, "sfx/ember/sizzle.wav") \
    X(EmberMagnet, "sfx/ember/magnet.wav") \
    X(EmberMagnetBurst, "sfx/ember/magnet_burst.wav") \
    X(EmberOrb, "sfx/ember/orb.wav") \
    X(EmberDarkBeam, "sfx/ember/dark_beam.wav") \
    X(EmberShadowWarn, "sfx/ember/shadow_warn.wav") \
    X(EmberShadowSpike, "sfx/ember/shadow_spike.wav") \
    X(EmberTide, "sfx/ember/tide.wav") \
    X(EmberPlummet, "sfx/ember/plummet.wav") \
    X(EmberVoidBurst, "sfx/ember/void_burst.wav") \
    X(EmberLantern, "sfx/ember/lantern.wav") \
    X(EmberRest, "sfx/ember/rest.wav") \
    X(EmberChest, "sfx/ember/chest.wav") \
    X(EmberAbility, "sfx/ember/ability.wav") \
    X(EmberEmber, "sfx/ember/ember.wav") \
    X(EmberBreak, "sfx/ember/break.wav") \
    X(EmberSeal, "sfx/ember/seal.wav") \
    X(EmberSealed, "sfx/ember/sealed.wav") \
    X(EmberChoice, "sfx/ember/choice.wav") \
    X(EmberPick, "sfx/ember/pick.wav") \
    X(EmberGlim, "sfx/ember/glim.wav") \
    X(EmberHeartPickup, "sfx/ember/heart_pickup.wav") \
    X(EmberRecover, "sfx/ember/recover.wav") \
    X(EmberRegion, "sfx/ember/region.wav") \
    X(EmberVictory, "sfx/ember/victory.wav")

// Looping tracks.
#define ARCADEHUB_MUSIC(X) \
    X(Moss, "music/moss.ogg") \
    X(Crystal, "music/crystal.ogg") \
    X(Forge, "music/forge.ogg") \
    X(Heart, "music/heart.ogg") \
    X(Boss, "music/boss.ogg") \
    X(Final, "music/final.ogg") \
    X(EchoNeon, "music/arcade/echo_neon.ogg")

#define ARCADEHUB_SOUND_ID(name, path) name,
enum class Sfx { ARCADEHUB_SOUNDS(ARCADEHUB_SOUND_ID) Count };
enum class Music { ARCADEHUB_MUSIC(ARCADEHUB_SOUND_ID) Count };  // Count is silence
#undef ARCADEHUB_SOUND_ID
